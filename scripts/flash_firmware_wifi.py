#!/usr/bin/env python3
"""Build and install Pop-up Controller firmware over its dedicated Wi-Fi adapter."""

import argparse
import hashlib
import http.client
import json
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
from ipaddress import IPv4Address
from pathlib import Path
from urllib.parse import urlencode


DEFAULT_ADAPTER = "Wi-Fi ESP32"
DEFAULT_CONTROLLER_ADDRESS = "192.168.4.1"
OTA_TARGETS = {
    "pop-up-controller-v10-rev-e": "esp32",
    "pop-up-controller-v10-rev-e-esp32-s3": "esp32s3",
    "pop-up-controller-v10-rev-f-esp32-s3": "esp32s3",
}


def powershell_json(script):
    completed = subprocess.run(
        ["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", script],
        check=True,
        capture_output=True,
        text=True,
    )
    output = completed.stdout.strip()
    return json.loads(output) if output else None


def adapter_state(adapter_name):
    escaped = adapter_name.replace("'", "''")
    script = (
        f"$a=Get-NetAdapter -InterfaceAlias '{escaped}' -ErrorAction Stop;"
        f"$ips=@(Get-NetIPAddress -InterfaceAlias '{escaped}' -AddressFamily IPv4 "
        "-ErrorAction SilentlyContinue | Where-Object {$_.AddressState -eq 'Preferred'} | "
        "ForEach-Object {$_.IPAddress});"
        f"$gws=@(Get-NetRoute -InterfaceAlias '{escaped}' -AddressFamily IPv4 "
        "-DestinationPrefix '0.0.0.0/0' -ErrorAction SilentlyContinue | "
        "Sort-Object RouteMetric | ForEach-Object {$_.NextHop});"
        f"$profile=Get-NetConnectionProfile -InterfaceAlias '{escaped}' -ErrorAction SilentlyContinue;"
        "@{name=$a.InterfaceAlias;status=[string]$a.Status;ips=$ips;gateways=$gws;"
        "profile=$profile.Name}|ConvertTo-Json -Compress"
    )
    state = powershell_json(script)
    if not state or state.get("status") != "Up":
        raise RuntimeError(f"Wi-Fi adapter '{adapter_name}' is not up")
    ips = state.get("ips") or []
    if isinstance(ips, str):
        ips = [ips]
    if not ips:
        raise RuntimeError(f"Wi-Fi adapter '{adapter_name}' has no active IPv4 address")
    state["ips"] = ips
    gateways = state.get("gateways") or []
    state["gateways"] = [gateways] if isinstance(gateways, str) else gateways
    return state


def reconnect_adapter(adapter_name, profile_name):
    if not profile_name:
        return
    subprocess.run(
        ["netsh.exe", "wlan", "connect", f"name={profile_name}", f"interface={adapter_name}"],
        check=False,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


def candidate_addresses(state, override):
    values = [override] if override else state["gateways"] + [DEFAULT_CONTROLLER_ADDRESS]
    result = []
    for value in values:
        if value and value not in result and value != "0.0.0.0":
            try:
                result.append(str(IPv4Address(value)))
            except ValueError:
                raise RuntimeError(f"Invalid controller address: {value}")
    return result


def connection(address, source_ip, timeout):
    return http.client.HTTPConnection(address, 80, timeout=timeout, source_address=(source_ip, 0))


def request(address, source_ip, method, path, timeout, body=None, headers=None):
    conn = connection(address, source_ip, timeout)
    try:
        conn.request(method, path, body=body, headers=headers or {})
        response = conn.getresponse()
        payload = response.read()
        return response.status, payload
    finally:
        conn.close()


def discover_controller(state, address_override, timeout):
    errors = []
    for address in candidate_addresses(state, address_override):
        for source_ip in state["ips"]:
            try:
                status_code, payload = request(address, source_ip, "GET", "/api/status", timeout)
                if status_code != 200:
                    raise RuntimeError(f"HTTP {status_code}")
                status = json.loads(payload.decode("utf-8"))
                required = ("firmware", "board_id", "unique_id", "bench_mode")
                if any(field not in status for field in required):
                    raise RuntimeError("response does not identify a Pop-up Controller")
                if not str(status["board_id"]).startswith("pop-up-controller-v10-"):
                    raise RuntimeError("unexpected controller board ID")
                page_status, _ = request(address, source_ip, "GET", "/firmware", timeout)
                if page_status != 200:
                    raise RuntimeError("controller does not support Wi-Fi firmware updates")
                return address, source_ip, status
            except (OSError, ValueError, RuntimeError) as exc:
                errors.append(f"{address} via {source_ip}: {exc}")
    raise RuntimeError("No valid controller found on the selected adapter (" + "; ".join(errors) + ")")


def build_bundle(project_root, output_dir, env_names):
    command = [
        sys.executable,
        str(project_root / "scripts" / "export_flash_bundle.py"),
        "--output-dir",
        output_dir,
    ]
    for env_name in env_names or []:
        command.extend(("--env", env_name))
    print("[wifi-flash] Building a fresh release bundle...", flush=True)
    subprocess.run(command, cwd=project_root, check=True)
    archives = sorted((project_root / output_dir).glob("*.zip"), key=lambda path: path.stat().st_mtime, reverse=True)
    if not archives:
        raise RuntimeError(f"Bundle export produced no ZIP in {project_root / output_dir}")
    return archives[0]


def read_firmware(bundle_path, board_id):
    with zipfile.ZipFile(bundle_path) as bundle:
        try:
            manifest = json.loads(bundle.read("flash_manifest.json"))
        except KeyError as exc:
            raise RuntimeError("Bundle is missing flash_manifest.json") from exc
        if manifest.get("manifest_format") != 2 or manifest.get("project") != "pop-up-controller-v10":
            raise RuntimeError("Unsupported firmware bundle")
        board = next((entry for entry in manifest.get("boards", []) if entry.get("board_id") == board_id), None)
        if not board:
            raise RuntimeError(f"Bundle contains no image for {board_id}")
        if board_id not in OTA_TARGETS or board.get("chip") != OTA_TARGETS[board_id]:
            raise RuntimeError(f"Incorrect firmware chip for {board_id}")
        application = board.get("application") or {}
        image_path = application.get("path")
        if not image_path:
            raise RuntimeError("Bundle manifest has no application image path")
        try:
            firmware = bundle.read(image_path)
        except KeyError as exc:
            raise RuntimeError(f"Bundle is missing {image_path}") from exc
    digest = hashlib.sha256(firmware).hexdigest()
    if application.get("size") != len(firmware):
        raise RuntimeError("Firmware size does not match the bundle manifest")
    if str(application.get("sha256", "")).lower() != digest:
        raise RuntimeError("Firmware SHA-256 does not match the bundle manifest")
    return manifest, board, firmware, digest


def upload_firmware(address, source_ip, timeout, board_id, firmware, digest):
    curl = shutil.which("curl.exe") or shutil.which("curl")
    if not curl:
        raise RuntimeError("curl is required for the multipart firmware upload")
    query = urlencode({"board": board_id, "size": len(firmware), "sha256": digest})
    url = f"http://{address}/api/update/application?{query}"
    with tempfile.TemporaryDirectory(prefix="popup_wifi_upload_") as temp_dir:
        image_path = Path(temp_dir) / "firmware.bin"
        response_path = Path(temp_dir) / "response.txt"
        image_path.write_bytes(firmware)
        command = [
            curl,
            "--noproxy",
            "*",
            "--interface",
            source_ip,
            "--connect-timeout",
            "10",
            "--max-time",
            str(timeout),
            "--fail-with-body",
            "--progress-bar",
            "--output",
            str(response_path),
            "--form",
            f"image=@{image_path};type=application/octet-stream",
            url,
        ]
        completed = subprocess.run(command, check=False)
        payload = response_path.read_text(encoding="utf-8", errors="replace") if response_path.exists() else ""
        if completed.returncode != 0:
            detail = f": {payload.strip()}" if payload.strip() else ""
            raise RuntimeError(f"Firmware upload failed with curl exit code {completed.returncode}{detail}")


def reboot_controller(address, source_ip, timeout):
    status, payload = request(address, source_ip, "POST", "/api/update/reboot", timeout, body=b"")
    if not 200 <= status < 300:
        raise RuntimeError(f"Controller rejected reboot: HTTP {status}: {payload.decode(errors='replace')}")


def verify_reboot(
    adapter_name,
    profile_name,
    address_override,
    expected_version,
    expected_timestamp,
    timeout,
    wait_seconds,
):
    deadline = time.monotonic() + wait_seconds
    last_error = None
    while time.monotonic() < deadline:
        time.sleep(2)
        try:
            state = adapter_state(adapter_name)
            _, _, status = discover_controller(state, address_override, timeout)
            if status.get("firmware") != expected_version:
                raise RuntimeError(
                    f"controller reports firmware {status.get('firmware')}, expected {expected_version}"
                )
            if status.get("build_timestamp") != expected_timestamp:
                raise RuntimeError(
                    "controller reports build timestamp "
                    f"{status.get('build_timestamp')}, expected {expected_timestamp}"
                )
            return status
        except (OSError, subprocess.SubprocessError, RuntimeError) as exc:
            last_error = exc
            reconnect_adapter(adapter_name, profile_name)
    raise RuntimeError(f"Controller did not return with the expected firmware: {last_error}")


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adapter", default=DEFAULT_ADAPTER, help="Windows interface alias to use")
    parser.add_argument("--bundle", type=Path, help="Use an existing release ZIP instead of building one")
    parser.add_argument(
        "--env",
        action="append",
        dest="env_names",
        help="PlatformIO environment to include in a newly built bundle; may be repeated",
    )
    parser.add_argument("--output-dir", default="firmware_builds", help="Bundle output directory")
    parser.add_argument("--address", help="Controller IPv4 address override")
    parser.add_argument("--timeout", type=float, default=10, help="HTTP timeout in seconds")
    parser.add_argument(
        "--upload-timeout",
        type=float,
        default=120,
        help="Upload and controller flash-verification timeout in seconds",
    )
    parser.add_argument("--reboot-timeout", type=float, default=60, help="Post-update verification timeout")
    return parser.parse_args()


def main():
    args = parse_args()
    if args.bundle and args.env_names:
        raise RuntimeError("--env cannot be combined with --bundle")
    project_root = Path(__file__).resolve().parents[1]
    bundle_path = (
        args.bundle.resolve()
        if args.bundle
        else build_bundle(project_root, args.output_dir, args.env_names)
    )
    if not bundle_path.is_file():
        raise RuntimeError(f"Bundle not found: {bundle_path}")

    state = adapter_state(args.adapter)
    address, source_ip, controller = discover_controller(state, args.address, args.timeout)
    profile_name = controller.get("ssid")
    if controller["board_id"] not in OTA_TARGETS:
        raise RuntimeError(f"Wi-Fi update is not supported for {controller['board_id']}")

    manifest, board, firmware, digest = read_firmware(bundle_path, controller["board_id"])
    expected_version = board.get("build_version") or manifest.get("build_version")
    expected_timestamp = board.get("build_timestamp") or manifest.get("build_timestamp")
    print(
        f"[wifi-flash] Flashing {controller['board_id']} at {address} via {args.adapter} "
        f"({source_ip}): {controller['firmware']} -> {expected_version}",
        flush=True,
    )
    upload_firmware(address, source_ip, args.upload_timeout, controller["board_id"], firmware, digest)
    print("[wifi-flash] Firmware verified by controller; rebooting...", flush=True)
    reboot_controller(address, source_ip, args.timeout)
    verified = verify_reboot(
        args.adapter,
        profile_name,
        args.address,
        expected_version,
        expected_timestamp,
        args.timeout,
        args.reboot_timeout,
    )
    print(
        f"[wifi-flash] Success: controller is running firmware {verified['firmware']} "
        f"built {verified['build_timestamp']}",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as exc:
        print(f"[wifi-flash] ERROR: build failed with exit code {exc.returncode}", file=sys.stderr)
        sys.exit(exc.returncode or 1)
    except Exception as exc:
        print(f"[wifi-flash] ERROR: {exc}", file=sys.stderr)
        sys.exit(1)
