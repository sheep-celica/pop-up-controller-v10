#include "services/wifi/portal_assets.h"

namespace portal_assets
{
const char APP_JS_V2[] = R"JS((function () {
  "use strict";

  var page = document.body.getAttribute("data-page");
  var content = document.getElementById("page-content");
  var notice = document.getElementById("notice");
  var titles = {
    overview: "Overview",
    statistics: "Statistics",
    manufacturing: "Manufacturing",
    errors: "Errors",
    configuration: "Configuration",
    diagnostics: "Diagnostics",
    firmware: "Firmware update",
    "configuration-pop-up": "Pop-up behavior",
    "configuration-inputs": "Inputs and remote",
    "configuration-safety": "Safety and faults",
    "configuration-power": "Power and bench mode",
    "configuration-calibration": "Calibration",
    "configuration-wifi": "Wi-Fi"
  };

  function escapeHtml(value) {
    var node = document.createElement("span");
    node.textContent = value === null || value === undefined || value === "" ? "-" : String(value);
    return node.innerHTML;
  }

  function request(path) {
    var controller = new AbortController();
    var timer = setTimeout(function () { controller.abort(); }, 5000);
    return fetch(path, { cache: "no-store", signal: controller.signal }).then(function (response) {
      clearTimeout(timer);
      if (!response.ok) throw new Error("HTTP " + response.status);
      return response.json();
    });
  }

  function row(label, value) {
    return '<div class="data-row"><span>' + escapeHtml(label) + '</span><output>' + escapeHtml(value) + '</output></div>';
  }

  function panel(title, body, subtitle) {
    return '<section class="panel"><div class="section-title"><div><h2>' + escapeHtml(title) + '</h2>' +
      (subtitle ? '<small>' + escapeHtml(subtitle) + '</small>' : '') + '</div></div>' + body + '</section>';
  }

  function metric(label, value) {
    return '<div class="metric"><small>' + escapeHtml(label) + '</small><strong>' + escapeHtml(value) + '</strong></div>';
  }

  function number(value) {
    return Number(value || 0).toLocaleString();
  }

  function duration(seconds) {
    seconds = Number(seconds || 0);
    var days = Math.floor(seconds / 86400);
    var hours = Math.floor((seconds % 86400) / 3600);
    var minutes = Math.floor((seconds % 3600) / 60);
    return (days ? days + "d " : "") + (hours ? hours + "h " : "") + minutes + "m";
  }

  function setOnline(isOnline) {
    var badge = document.getElementById("live-badge");
    if (!badge) return;
    badge.textContent = isOnline ? "Live" : "Offline";
    badge.className = "badge " + (isOnline ? "good" : "bad");
  }

  function showError(error) {
    setOnline(false);
    if (notice) {
      notice.hidden = false;
      notice.textContent = error.name === "AbortError" ? "Controller request timed out." : "Could not load controller data: " + error.message;
    }
    if (content) content.innerHTML = panel("Connection unavailable", '<div class="empty">Reload this page after reconnecting to the controller Wi-Fi.</div>');
  }

  function renderHome() {
    request("/api/status").then(function (status) {
      var quick = document.getElementById("quick-status");
      quick.className = "status-strip online";
      quick.innerHTML = '<span class="pulse"></span><span>Connected</span>';
    }).catch(function (error) {
      var quick = document.getElementById("quick-status");
      quick.innerHTML = '<span class="pulse"></span><span>' + (error.name === "AbortError" ? "Timed out" : "Connection unavailable") + "</span>";
    });
  }

  function renderOverview(status) {
    return panel("Controller", '<div class="data-list">' +
      row("Firmware", status.firmware) + '<div class="data-row"><span>Build</span><output class="no-wrap">' + escapeHtml(status.build_timestamp) + '</output></div>' + row("Board", status.board_name) +
      row("Board ID", status.board_id) + row("Bench mode", status.bench_mode ? "Active" : "Inactive") +
      row("Light switch", status.light_switch) + row("RH pop-up", status.rh_state) + row("LH pop-up", status.lh_state) +
      row("Battery", Number(status.battery_voltage_v).toFixed(2) + " V") + row("Hotspot temperature", status.hotspot_temperature) +
      row("Ambient temperature", status.ambient_temperature) + '</div>') +
      panel("Wi-Fi", '<div class="data-list">' + row("Unique ID", status.unique_id) + row("SSID", status.ssid) +
      row("Address", status.ip) + row("Hostname", "controller.local") + row("Connected clients", status.clients) +
      row("Wi-Fi uptime", duration(status.wifi_uptime_s)) + row("Stored errors", status.error_count) + '</div>');
  }

  function renderStatistics(stats) {
    return panel("Lifetime", '<div class="metric-grid">' + metric("Boot count", number(stats.boot_count)) + metric("Total runtime", duration(stats.total_runtime_s)) + '</div>') +
      panel("Pop-up movement", '<div class="metric-grid">' + metric("RH cycles", number(stats.rh_cycles)) + metric("LH cycles", number(stats.lh_cycles)) +
      metric("RH movement", duration(stats.rh_move_time_ms / 1000)) + metric("LH movement", duration(stats.lh_move_time_ms / 1000)) +
      metric("RH errors", number(stats.rh_errors)) + metric("LH errors", number(stats.lh_errors)) + '</div>') +
      panel("Inputs", '<div class="metric-grid">' + metric("RH button", number(stats.rh_button_presses)) + metric("LH button", number(stats.lh_button_presses)) +
      metric("Both button", number(stats.bh_button_presses)) + metric("Remote 1", number(stats.remote_1_presses)) +
      metric("Remote 2", number(stats.remote_2_presses)) + metric("Remote 3", number(stats.remote_3_presses)) + metric("Remote 4", number(stats.remote_4_presses)) + '</div>');
  }

  function renderManufacturing(data) {
    return panel("Production identity", '<div class="data-list">' + row("Status", data.locked ? "Provisioned and locked" : "Not provisioned") +
      row("Manufacture date", data.manufacture_date) + row("Product serial", data.serial_number) + row("Board serial", data.board_serial) +
      row("Recorded revision", data.board_revision) + row("Intended car", data.car_model) + row("Initial firmware", data.initial_firmware) +
      row("Compiled board", data.compiled_board) + row("Wi-Fi unique ID", data.unique_id) + '</div>');
  }

  function renderErrors(data) {
    var cards = '<div class="empty">No stored errors.</div>';
    if (data.entries.length) {
      cards = data.entries.map(function (entry) {
        return '<article class="error-card"><strong>' + escapeHtml(entry.name) + '</strong><small>Raw code ' + entry.code +
          ' - Boot ' + number(entry.boot_count) + ' - ' + number(entry.timestamp_ms) + ' ms</small><small>' +
          (entry.battery_mv / 1000).toFixed(2) + ' V - ' + (entry.temperature_decic / 10).toFixed(1) + ' C</small></article>';
      }).join("");
    }
    return panel(data.count + " stored error(s)", cards, data.new_since_boot ? "A new error occurred during this boot." : "No new error occurred during this boot.");
  }

  function renderConfiguration() {
    var areas = [["pop-up", "\u25d0", "Pop-up behavior", "Sleepy-eye behavior and position"], ["inputs", "\u21c4", "Inputs and remote", "Remote mappings and headlight behavior"],
      ["safety", "!", "Safety and faults", "Stall protection and fault reporting"], ["power", "\u23fb", "Power and bench mode", "Power-off timing and forced bench mode"],
      ["calibration", "\u223f", "Calibration", "Battery and movement calibration"], ["wifi", "\u25c9", "Wi-Fi", "Identity and radio status"]];
    return panel("Configuration areas", '<div class="config-grid">' + areas.map(function (area) {
      return '<a class="config-card" href="/configuration-' + area[0] + '"><span class="config-icon">' + area[1] + '</span><span><strong>' + area[2] + '</strong><small>' + area[3] + '</small></span></a>';
    }).join("") + '</div>');
  }

  function checkbox(name, label, checked) {
    return '<label class="toggle-row"><span><strong>' + label + '</strong></span><input name="' + name + '" type="checkbox"' + (checked ? ' checked' : '') + '></label>';
  }

  function input(name, label, value, type, min, max, step) {
    return '<label class="field"><span>' + label + '</span><input name="' + name + '" type="' + (type || 'number') + '" value="' + escapeHtml(value) + '"' +
      (min !== undefined ? ' min="' + min + '"' : '') + (max !== undefined ? ' max="' + max + '"' : '') + (step ? ' step="' + step + '"' : '') + ' required></label>';
  }

  function configurationForm(action, body, note) {
    return '<form id="configuration-form" data-action="' + action + '">' + panel(titles[page], body, note) + '<button class="button primary wide" type="submit">Save configuration</button></form>';
  }

  function confirmationDialog(id, title, message, confirmText) {
    return '<dialog id="' + id + '"><h2>' + title + '</h2><p>' + message + '</p><div class="dialog-actions"><button class="button ghost" data-dialog-cancel type="button">Cancel</button><button class="button danger" data-dialog-confirm type="button">' + confirmText + '</button></div></dialog>';
  }

  function positionSelector(selected, disabled) {
    var html = '<fieldset class="position-selector"' + (disabled ? ' disabled' : '') + '><legend>Fixed position</legend><div class="position-options">';
    for (var position = 0; position <= 6; position++) html += '<label><input type="radio" name="position" value="' + position + '"' + (position === Number(selected) ? ' checked' : '') + '><span>' + position + '</span></label>';
    return html + '</div></fieldset>';
  }

  function renderConfigurationPage(data) {
    if (page === "configuration-pop-up") return configurationForm("sleepy", '<div class="safety-setting">' + checkbox("headlights", "Allow sleepy-eye with headlights", data.sleepy_headlights) + '<small>Warning: enabling this can reduce headlight visibility.</small></div>' + checkbox("override_enabled", "Use fixed sleepy-eye position", data.sleepy_override_enabled) + positionSelector(data.sleepy_override_position, !data.sleepy_override_enabled)) + confirmationDialog("sleepy-warning", "Allow sleepy-eye with headlights?", "This disables a safety restriction and may reduce forward visibility while the headlights are on. Only continue if you understand the risk.", "Allow anyway");
    if (page === "configuration-inputs") return configurationForm("remote", checkbox("headlights", "Allow remote inputs with headlights", data.remote_headlights) + '<div class="metric-grid">' + data.remote_mapping.map(function (value, index) { return input("input" + (index + 1), "Remote input " + (index + 1) + " pin", value, "number", 0, 255, 1); }).join("") + '</div>');
    if (page === "configuration-safety") return configurationForm("safety", checkbox("illumination_reporting", "Report illumination faults", data.illumination_reporting) + checkbox("stall_enabled", "Motor stall protection", data.stall_enabled) + input("current_a", "Stall current (A)", data.stall_current_a, "number", 0.5, 20, 0.1) + input("duration_ms", "Qualification time (ms)", data.stall_duration_ms, "number", 1, 2500, 1) + input("blanking_ms", "Startup blanking (ms)", data.stall_blanking_ms, "number", 0, 2500, 1), data.stall_supported ? "Changes apply to both motors." : "Stall configuration is not supported on this board.");
    if (page === "configuration-power") return configurationForm("power", input("idle_timeout_s", "Idle sleep/power-off timeout (seconds)", data.idle_timeout_s, "number", 0, 4294967295, 1) + checkbox("forced_bench", "Force bench mode after reboot", data.forced_bench_enabled), "Forced bench-mode changes take effect after reboot.");
    if (page === "configuration-calibration") return configurationForm("calibration", input("battery_a", "Battery calibration scale", data.battery_a, "number", undefined, undefined, 0.000001) + input("battery_b", "Battery calibration offset (V)", data.battery_b, "number", undefined, undefined, 0.000001), "Motor-current and timing calibration workflows will be added separately because they require guided measurements.");
    if (page === "configuration-wifi") return configurationForm("wifi", checkbox("wifi_enabled", "Enable Wi-Fi portal after reboot", data.wifi_enabled) + '<div class="data-list">' + row("SSID", data.ssid || "Pop-up Controller") + row("Hostname", "controller.local") + '</div>', "The unique Wi-Fi identity is managed by the controller.") + confirmationDialog("wifi-warning", "Disable the Wi-Fi portal?", "Wi-Fi will remain available until reboot. After reboot, it can only be re-enabled by erasing controller settings or connecting the controller to a computer over USB.", "Disable after reboot");
    return "";
  }

  function bindConfigurationForm() {
    var form = document.getElementById("configuration-form");
    if (!form) return;
    var override = form.querySelector('input[name="override_enabled"]');
    var positions = form.querySelector('.position-selector');
    if (override && positions) override.addEventListener("change", function () { positions.disabled = !override.checked; });

    function confirmToggle(toggleName, dialogId, dangerousState) {
      var toggle = form.querySelector('input[name="' + toggleName + '"]');
      var dialog = document.getElementById(dialogId);
      if (!toggle || !dialog) return;
      toggle.addEventListener("change", function () {
        if (toggle.checked !== dangerousState) return;
        dialog.showModal();
      });
      dialog.querySelector("[data-dialog-cancel]").addEventListener("click", function () { toggle.checked = !dangerousState; dialog.close(); });
      dialog.querySelector("[data-dialog-confirm]").addEventListener("click", function () { dialog.close(); });
      dialog.addEventListener("cancel", function (event) { event.preventDefault(); toggle.checked = !dangerousState; dialog.close(); });
    }
    confirmToggle("headlights", "sleepy-warning", true);
    confirmToggle("wifi_enabled", "wifi-warning", false);
    form.addEventListener("submit", function (event) {
      event.preventDefault();
      var button = form.querySelector("button[type=submit]");
      button.disabled = true;
      var body = new URLSearchParams(new FormData(form));
      body.set("action", form.getAttribute("data-action"));
      fetch("/api/configuration", { method: "POST", body: body, cache: "no-store" }).then(function (response) {
        if (!response.ok) throw new Error("HTTP " + response.status);
        notice.hidden = false; notice.className = "notice success"; notice.textContent = "Configuration accepted.";
      }).catch(showError).then(function () { button.disabled = false; });
    });
  }

  function renderDiagnostics(data) {
    return panel("Diagnostic state", '<div class="data-list">' + row("Mode", data.mode) + row("Active", data.active ? "Yes" : "No") +
      row("Motion test active", data.motion_active ? "Yes" : "No") + row("Light switch safe", data.light_switch_off ? "OFF" : "Active") +
      row("Bench mode", data.bench_mode ? "Active" : "Inactive") + '</div>') +
      panel("Controls", '<div class="empty">Diagnostic controls are not enabled yet.</div>');
  }

  function loadPage() {
    if (page === "home") { renderHome(); return; }
    document.getElementById("page-title").textContent = titles[page] || "Controller";
    if (page === "configuration") { content.innerHTML = renderConfiguration(); setOnline(true); return; }
    if (page.indexOf("configuration-") === 0) {
      var back = document.querySelector(".back");
      if (back) { back.href = "/configuration"; back.textContent = "\u2039 Configuration"; }
      request("/api/configuration").then(function (data) { content.innerHTML = renderConfigurationPage(data); bindConfigurationForm(); setOnline(true); }).catch(showError);
      return;
    }
    var paths = { overview: "/api/status", statistics: "/api/statistics", manufacturing: "/api/manufacturing", errors: "/api/errors", diagnostics: "/api/diagnostics", firmware: "/api/status" };
    request(paths[page]).then(function (data) {
      if (page === "overview") content.innerHTML = renderOverview(data);
      if (page === "statistics") content.innerHTML = renderStatistics(data);
      if (page === "manufacturing") content.innerHTML = renderManufacturing(data);
      if (page === "errors") content.innerHTML = renderErrors(data);
      if (page === "diagnostics") content.innerHTML = renderDiagnostics(data);
      if (page === "firmware") content.innerHTML = panel("Current firmware", '<div class="data-list">' + row("Version", data.firmware) + '<div class="data-row"><span>Build</span><output class="no-wrap">' + escapeHtml(data.build_timestamp) + '</output></div>' + row("Target board", data.board_id) + '</div>') + panel("Upload firmware", '<div class="empty">Web upload is not enabled yet.</div>');
      setOnline(true);
    }).catch(showError);
  }

  loadPage();
  if (page === "overview") setInterval(loadPage, 3000);
}());)JS";
}
