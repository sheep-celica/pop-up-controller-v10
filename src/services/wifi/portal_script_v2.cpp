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
    firmware: "Firmware update"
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
      quick.innerHTML = '<span class="pulse"></span><span>' + escapeHtml(status.ssid) + " - " + status.clients + " connected client(s)</span>";
    }).catch(function (error) {
      var quick = document.getElementById("quick-status");
      quick.innerHTML = '<span class="pulse"></span><span>' + (error.name === "AbortError" ? "Controller request timed out" : "Controller status unavailable") + "</span>";
    });
  }

  function renderOverview(status) {
    return panel("Controller", '<div class="data-list">' +
      row("Firmware", status.firmware) + row("Build", status.build_timestamp) + row("Board", status.board_name) +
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
    var areas = [["Pop-up behavior", "Sleepy-eye behavior, position, and movement timing"], ["Inputs and remote", "Remote mappings, pairing, and headlight behavior"],
      ["Safety and faults", "Stall protection, fault reporting, and lockouts"], ["Power and bench mode", "Power-off timing and forced bench mode"],
      ["Calibration", "Battery, motor-current, and timing calibration"], ["Wi-Fi", "Identity, radio status, and future security settings"]];
    return panel("Configuration areas", '<div class="config-grid">' + areas.map(function (area) {
      return '<div class="config-card disabled"><strong>' + area[0] + '</strong><small>' + area[1] + '</small></div>';
    }).join("") + '</div>');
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
    var paths = { overview: "/api/status", statistics: "/api/statistics", manufacturing: "/api/manufacturing", errors: "/api/errors", diagnostics: "/api/diagnostics", firmware: "/api/status" };
    request(paths[page]).then(function (data) {
      if (page === "overview") content.innerHTML = renderOverview(data);
      if (page === "statistics") content.innerHTML = renderStatistics(data);
      if (page === "manufacturing") content.innerHTML = renderManufacturing(data);
      if (page === "errors") content.innerHTML = renderErrors(data);
      if (page === "diagnostics") content.innerHTML = renderDiagnostics(data);
      if (page === "firmware") content.innerHTML = panel("Current firmware", '<div class="data-list">' + row("Version", data.firmware) + row("Build", data.build_timestamp) + row("Target board", data.board_id) + '</div>') + panel("Upload firmware", '<div class="empty">Web upload is not enabled yet.</div>');
      setOnline(true);
    }).catch(showError);
  }

  loadPage();
  if (page === "overview") setInterval(loadPage, 3000);
}());)JS";
}
