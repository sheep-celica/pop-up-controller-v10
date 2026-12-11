#include "services/wifi/portal_assets.h"

namespace portal_assets
{
const char APP_JS_V2[] = R"JS((function () {
  "use strict";

  var page = document.body.getAttribute("data-page");
  var content = document.getElementById("page-content");
  var notice = document.getElementById("notice");
  var titles = {
    statistics: "Statistics",
    manufacturing: "Controller information",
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

  function showError(error) {
    if (notice) {
      notice.hidden = false;
      notice.textContent = error.name === "AbortError" ? "Controller request timed out." : "Could not load controller data: " + error.message;
    }
    if (content) content.innerHTML = panel("Connection unavailable", '<div class="empty">Reload this page after reconnecting to the controller Wi-Fi.</div>');
  }

  function renderStatistics(stats) {
    return panel("Lifetime", '<div class="metric-grid">' + metric("Boot count", number(stats.boot_count)) + metric("Total runtime", duration(stats.total_runtime_s)) + '</div>') +
      panel("Pop-up movement", '<div class="metric-grid">' + metric("RH cycles", number(stats.rh_cycles)) + metric("LH cycles", number(stats.lh_cycles)) +
      metric("RH movement", duration(stats.rh_move_time_ms / 1000)) + metric("LH movement", duration(stats.lh_move_time_ms / 1000)) +
      metric("RH errors", number(stats.rh_errors)) + metric("LH errors", number(stats.lh_errors)) + '</div>') +
      panel("Inputs", '<div class="metric-grid">' + metric("RH button", number(stats.rh_button_presses)) + metric("LH button", number(stats.lh_button_presses)) +
      metric("Both button", number(stats.bh_button_presses)) + metric("Toggle button", number(stats.toggle_button_presses)) + metric("Remote 1", number(stats.remote_1_presses)) +
      metric("Remote 2", number(stats.remote_2_presses)) + metric("Remote 3", number(stats.remote_3_presses)) + metric("Remote 4", number(stats.remote_4_presses)) + '</div>');
  }

  function renderManufacturing(data) {
    return panel("Production identity", '<div class="data-list">' + row("Status", data.locked ? "Provisioned and locked" : "Not provisioned") +
      row("Manufacture date", data.manufacture_date) + row("Product serial", data.serial_number) + row("Board serial", data.board_serial) +
      row("Board revision", data.board_revision) + row("Intended car", data.car_model) + row("Initial firmware", data.initial_firmware) +
      row("Compiled board", data.compiled_board) + row("Wi-Fi unique ID", data.unique_id) + '</div>');
  }

  function renderErrors(data) {
    var entries = data.entries;
    var currentBoot = Number(data.current_boot_count);
    var currentEntries = entries.filter(function (entry) { return Number(entry.boot_count) === currentBoot; });
    var olderEntries = entries.filter(function (entry) { return Number(entry.boot_count) !== currentBoot; });
    var labels = ["RH pop-up timeout", "RH motor overcurrent", "LH pop-up timeout", "LH motor overcurrent",
      "High temperature", "Critical temperature", "Low battery voltage", "Temperature sensor malfunction",
      "Remote expander disconnected", "RH sensing fault", "LH sensing fault", "RH motor fault",
      "LH motor fault", "Illumination fault"];
    var warningCodes = { 4: true, 6: true, 8: true };

    function runtime(milliseconds) {
      var minutes = Math.floor(Number(milliseconds) / 60000);
      if (minutes === 0) return "<1 min";
      return Math.floor(minutes / 60) + "h " + String(minutes % 60).padStart(2, "0") + "m";
    }

    function errorCard(entry) {
      var severity = warningCodes[entry.code] ? "warning" : "error";
      return '<article class="error-card ' + severity + '"><header class="error-card-header"><h3 class="error-title">' +
        escapeHtml(labels[entry.code] || entry.name) + '</h3><span class="error-severity">' + (severity === "warning" ? "Warning" : "Error") +
        '</span></header><dl class="error-data"><div><dt>Error code</dt><dd>' + number(entry.code) +
        '</dd></div><div><dt>Boot cycle</dt><dd>' + number(entry.boot_count) + '</dd></div><div><dt>Runtime</dt><dd>' +
        escapeHtml(runtime(entry.timestamp_ms)) + '</dd></div><div><dt>Battery</dt><dd>' + (entry.battery_mv / 1000).toFixed(2) +
        ' V</dd></div><div><dt>Temp</dt><dd>' + (entry.temperature_decic / 10).toFixed(1) + ' \u00b0C</dd></div></dl></article>';
    }

    function errorList(items, emptyTitle, emptyText) {
      if (items.length) return '<div class="error-list">' + items.map(errorCard).join("") + '</div>';
      return '<div class="error-empty"><span class="error-empty-icon">\u2713</span><strong>' + emptyTitle +
        '</strong><small>' + emptyText + '</small></div>';
    }

    var clearAction = data.count > 0 ? '<div class="error-actions"><button id="clear-errors-button" class="button danger" type="button">Clear errors</button></div>' +
      '<dialog id="clear-errors-dialog"><h2>Clear all errors?</h2><p>This will permanently remove all stored error codes. This cannot be undone.</p>' +
      '<div class="dialog-actions"><button class="button ghost" type="button" data-clear-cancel>Cancel</button>' +
      '<button class="button danger" type="button" data-clear-confirm>Clear all errors</button></div></dialog>' : '';
    return clearAction + panel("Errors from this boot cycle", errorList(currentEntries, "No errors this boot", "No faults have been recorded since the controller started.")) +
      panel("Errors from previous boot cycles", errorList(olderEntries, "No older stored errors", "There are no faults from previous boot cycles."));
  }

  function bindErrorActions() {
    var button = document.getElementById("clear-errors-button");
    var dialog = document.getElementById("clear-errors-dialog");
    if (!button || !dialog) return;
    button.addEventListener("click", function () { dialog.showModal(); });
    dialog.querySelector("[data-clear-cancel]").addEventListener("click", function () { dialog.close(); });
    dialog.querySelector("[data-clear-confirm]").addEventListener("click", function () {
      var confirmButton = dialog.querySelector("[data-clear-confirm]");
      confirmButton.disabled = true;
      confirmButton.textContent = "Clearing...";
      fetch("/api/errors/clear", { method: "POST", cache: "no-store" }).then(function (response) {
        if (!response.ok) throw new Error("HTTP " + response.status);
        dialog.close();
        function refreshWhenCleared(attempt) {
          request("/api/errors").then(function (data) {
            if (data.count > 0 && attempt < 20) {
              window.setTimeout(function () { refreshWhenCleared(attempt + 1); }, 100);
              return;
            }
            content.innerHTML = renderErrors(data);
            bindErrorActions();
          }).catch(showError);
        }
        window.setTimeout(function () { refreshWhenCleared(0); }, 100);
      }).catch(function (error) {
        confirmButton.disabled = false;
        confirmButton.textContent = "Clear all errors";
        if (notice) { notice.hidden = false; notice.textContent = "Could not clear errors: " + error.message; }
      });
    });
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

  function remoteActionSelect(index, selected) {
    var labels = ["No action", "Wink right", "Wink left", "Wink both", "Toggle sleepy-eye mode"];
    return '<label class="remote-mapping"><span class="remote-tag">' + "ABCD"[index] + '</span><span>Button ' + "ABCD"[index] + '</span><select name="action' + (index + 1) + '" aria-label="Action for button ' + "ABCD"[index] + '">' + labels.map(function (label, value) { return '<option value="' + value + '"' + (Number(selected) === value ? ' selected' : '') + '>' + label + '</option>'; }).join("") + '</select></label>';
  }

  function remoteConfiguration(data) {
    var actions = data.remote_actions || [1, 2, 3, 4];
    var keys = "ABCD".split("").map(function (letter, index) { return '<span class="remote-key remote-key-' + (index + 1) + '" data-remote-key="' + (index + 1) + '">' + letter + '</span>'; }).join("");
    return '<div class="remote-layout"><div class="remote-preview" aria-label="Four-button remote control"><div class="remote-signal" id="remote-signal" aria-label="Signal received">)))</div><div class="remote-body">' + keys + '<div class="remote-id">REMOTE ID<br><strong id="remote-id">Checking...</strong></div></div><div class="remote-state" id="remote-state">Checking receiver...</div><button class="button" id="pair-remote" type="button" disabled>Pair remote</button></div><div class="remote-mappings"><h3>Button assignments</h3>' + actions.map(function (action, index) { return remoteActionSelect(index, action); }).join("") + '</div></div>' + checkbox("headlights", "Allow remote inputs with headlights", data.remote_headlights) +
      '<dialog id="pair-confirm"><h2>Pair a new remote?</h2><p>Mapping a new remote will clear the old remote mapping. Continue?</p><div class="dialog-actions"><button class="button ghost" data-pair-cancel type="button">Cancel</button><button class="button primary" data-pair-next type="button">Next</button></div></dialog>' +
      '<dialog id="pair-progress"><h2>Pairing remote</h2><p>Aim the remote at the controller and start holding any of its 4 buttons.</p><div class="pair-countdown"><strong id="pair-seconds">15</strong><span>seconds remaining</span></div></dialog>' +
      '<dialog id="pair-timeout"><h2>Pairing timed out</h2><p>No remote was found.</p><div class="dialog-actions"><button class="button primary" data-pair-ok type="button">OK</button></div></dialog>';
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

  function popUpTimingTable(title, points) {
    var rows = (points || []).map(function (point) {
      return '<tr><td>' + Number(point.voltage_v).toFixed(1) + ' V</td><td>' + number(point.samples) +
        '</td><td>' + number(point.down_time_ms) + ' ms</td></tr>';
    }).join("");
    if (!rows) rows = '<tr><td colspan="3" class="timing-empty">No samples</td></tr>';
    return '<div class="timing-table-wrap"><table><caption>' + title + '</caption><thead><tr><th>Voltage</th><th>Samples</th><th>Time to go down</th></tr></thead><tbody>' + rows + '</tbody></table></div>';
  }

  function popUpConfiguration(data) {
    var warning = '<div class="safety-setting">' + checkbox("headlights", "Allow sleepy-eye with headlights on", data.sleepy_headlights) + '<small>Warning - this is unsafe as it overrides the light-switch stalk inputs.</small></div>';
    var basics = warning + checkbox("override_enabled", "Use fixed sleepy-eye position", data.sleepy_override_enabled) + positionSelector(data.sleepy_override_position, !data.sleepy_override_enabled);
    var advanced = '<section class="advanced-panel"><button class="advanced-heading" id="advanced-toggle" type="button" aria-expanded="false" aria-controls="advanced-body"><span>Advanced</span><b>⌄</b></button>' +
      '<div class="advanced-body" id="advanced-body" hidden>' +
      input("head_delay_ms", "Stable HEAD delay (100-5000 ms)", data.light_switch_head_delay_ms, "number", 100, 5000, 1) +
      input("off_delay_ms", "Stable OFF delay (100-5000 ms)", data.light_switch_off_delay_ms, "number", 100, 5000, 1) +
      input("sensing_debounce_ms", "Pop-up sensing de-bounce time (0-50 ms)", data.sensing_debounce_ms, "number", 0, 50, 1) +
      input("sensing_delay_us", "Pop-up sensing multiplex delay (0-5000 µs)", data.sensing_delay_us, "number", 0, 5000, 1) +
      '<div class="advanced-section timing-section"><h3>Pop-up timing table</h3><div class="timing-grid">' + popUpTimingTable("RH pop-up", data.rh_timing) + popUpTimingTable("LH pop-up", data.lh_timing) + '</div>' +
      '<figure class="timing-chart"><div class="chart-header"><strong>Time to go down vs. voltage</strong><span><i class="chart-dot rh"></i>RH pop-up <i class="chart-dot lh"></i>LH pop-up</span></div><svg id="timing-chart" viewBox="0 0 680 260" role="img" aria-label="Pop-up lowering time by battery voltage"></svg></figure><small class="read-only-note">Stored calibration data · Read-only</small></div></div></section>' +
      '<dialog id="advanced-warning"><h2>Advanced settings</h2><p>This section is not intended for regular users. Contact <a href="mailto:sheep.celica@gmail.com">sheep.celica@gmail.com</a> before changing these settings.</p><div class="dialog-actions"><button class="button ghost" data-advanced-cancel type="button">Cancel</button><button class="button primary" data-advanced-confirm type="button">Continue</button></div></dialog>';
    return '<form id="configuration-form" class="demo-config-form popup-config-form" data-action="sleepy"><section class="panel popup-main-panel" aria-label="Pop-up behavior settings">' + basics + '</section>' + advanced + '<button class="button primary wide" type="submit">Save configuration</button></form>' + confirmationDialog("sleepy-warning", "Safety warning", "This disables a safety restriction and could result in an unexpected loss of visibility at night. Only continue if you understand the risk.", "Continue");
  }

  function wifiConfiguration(data) {
    var body = '<div class="wifi-setting">' + checkbox("wifi_enabled", "Enable Wi-Fi portal", data.wifi_enabled !== false) +
      '<p class="wifi-description">Allows access to the controller\'s web interface.</p><p class="wifi-off-note" id="wifi-off-note" hidden>Wi-Fi will be disabled after the controller restarts.</p></div>' +
      '<p class="wifi-identity-caption">The unique Wi-Fi identity is managed by the controller.</p><dl class="wifi-identity"><div><dt>SSID</dt><dd>' + escapeHtml(data.ssid || "Pop-up Controller") +
      '</dd></div><div><dt>Hostname</dt><dd>controller.local</dd></div></dl>' +
      '<div class="wifi-password-setting"><label for="wifi-password"><strong>Wi-Fi password</strong></label><p>Set a new password for the controller\'s Wi-Fi network.</p>' +
      '<div class="wifi-password-field"><input id="wifi-password" name="wifi_password" type="password" placeholder="Enter new password" autocomplete="new-password" autocapitalize="none" spellcheck="false" minlength="8" maxlength="63" aria-describedby="wifi-password-hint">' +
      '<button class="wifi-reveal" id="wifi-reveal" type="button" aria-label="Show password" aria-pressed="false" title="Show password"><span aria-hidden="true">◉</span></button></div>' +
      '<small id="wifi-password-hint">8-63 printable ASCII characters. Leave empty to keep the current password.</small></div>';
    return '<form id="configuration-form" class="demo-config-form wifi-config-form" data-action="wifi"><section class="panel wifi-main-panel" aria-label="Wi-Fi settings">' + body + '</section><button class="button primary wide" type="submit">Save configuration</button></form>' + confirmationDialog("wifi-warning", "Disable Wi-Fi portal?", "After the controller restarts, the portal can only be restored through the wired service connection or by erasing the controller settings.", "Disable Wi-Fi");
  }

  function renderConfigurationPage(data) {
    if (page === "configuration-pop-up") return popUpConfiguration(data);
    if (page === "configuration-inputs") return configurationForm("remote", remoteConfiguration(data));
    if (page === "configuration-safety") return configurationForm("safety", checkbox("illumination_reporting", "Report illumination faults", data.illumination_reporting) + checkbox("stall_enabled", "Motor stall protection", data.stall_enabled) + input("current_a", "Stall current (A)", data.stall_current_a, "number", 0.5, 20, 0.1) + input("duration_ms", "Qualification time (ms)", data.stall_duration_ms, "number", 1, 2500, 1) + input("blanking_ms", "Startup blanking (ms)", data.stall_blanking_ms, "number", 0, 2500, 1), data.stall_supported ? "Changes apply to both motors." : "Stall configuration is not supported on this board.");
    if (page === "configuration-power") return configurationForm("power", input("idle_timeout_s", "Idle sleep/power-off timeout (seconds)", data.idle_timeout_s, "number", 0, 4294967295, 1) + checkbox("forced_bench", "Force bench mode after reboot", data.forced_bench_enabled), "Forced bench-mode changes take effect after reboot.");
    if (page === "configuration-calibration") return configurationForm("calibration", input("battery_a", "Battery calibration scale", data.battery_a, "number", undefined, undefined, 0.000001) + input("battery_b", "Battery calibration offset (V)", data.battery_b, "number", undefined, undefined, 0.000001), "Motor-current and timing calibration workflows will be added separately because they require guided measurements.");
    if (page === "configuration-wifi") return wifiConfiguration(data);
    return "";
  }

  function drawTimingChart() {
    var svg = document.getElementById("timing-chart");
    if (!svg) return;
    var ns = "http://www.w3.org/2000/svg";
    var tables = Array.prototype.slice.call(document.querySelectorAll(".timing-section table"));
    var series = tables.map(function (table, index) { return { cls: index ? "lh" : "rh", name: table.caption.textContent, points: Array.prototype.slice.call(table.tBodies[0].rows).map(function (row) { return { v: parseFloat(row.cells[0].textContent), ms: parseFloat(row.cells[2].textContent) }; }).filter(function (point) { return isFinite(point.v) && isFinite(point.ms); }) }; });
    var all = [].concat.apply([], series.map(function (item) { return item.points; }));
    if (!all.length) { svg.setAttribute("hidden", ""); return; }
    var W = 680, H = 260, L = 62, R = 22, T = 14, B = 46;
    var xMin = Math.floor((Math.min.apply(null, all.map(function (p) { return p.v; })) - 0.1) * 2) / 2;
    var xMax = Math.ceil((Math.max.apply(null, all.map(function (p) { return p.v; })) + 0.1) * 2) / 2;
    var yMin = Math.floor((Math.min.apply(null, all.map(function (p) { return p.ms; })) - 10) / 25) * 25;
    var yMax = Math.ceil((Math.max.apply(null, all.map(function (p) { return p.ms; })) + 10) / 25) * 25;
    if (xMin === xMax) { xMin -= 0.5; xMax += 0.5; }
    if (yMin === yMax) { yMin -= 25; yMax += 25; }
    function x(v) { return L + (v - xMin) / (xMax - xMin) * (W - L - R); }
    function y(v) { return H - B - (v - yMin) / (yMax - yMin) * (H - T - B); }
    function add(tag, attrs, value) { var node = document.createElementNS(ns, tag); Object.keys(attrs || {}).forEach(function (key) { node.setAttribute(key, attrs[key]); }); if (value !== undefined) node.textContent = value; svg.appendChild(node); return node; }
    for (var xv = xMin; xv <= xMax + 0.01; xv += 0.5) { add("line", { x1:x(xv), y1:T, x2:x(xv), y2:H-B, class:"chart-grid-line" }); add("text", { x:x(xv), y:H-B+19, "text-anchor":"middle", class:"chart-tick" }, xv.toFixed(1)); }
    var yStep = Math.max(25, Math.ceil((yMax-yMin)/5/25)*25);
    for (var yv = yMin; yv <= yMax; yv += yStep) { add("line", { x1:L, y1:y(yv), x2:W-R, y2:y(yv), class:"chart-grid-line" }); add("text", { x:L-9, y:y(yv)+4, "text-anchor":"end", class:"chart-tick" }, yv); }
    add("path", { d:"M"+L+" "+T+"V"+(H-B)+"H"+(W-R), class:"chart-axis", fill:"none" });
    add("text", { x:(L+W-R)/2, y:H-4, "text-anchor":"middle", class:"chart-label" }, "Voltage (V)");
    series.forEach(function (item) { item.points.forEach(function (point) { var circle = add("circle", { cx:x(point.v), cy:y(point.ms), r:5, class:"chart-point "+item.cls }); var title = document.createElementNS(ns, "title"); title.textContent = item.name+": "+point.v.toFixed(1)+" V · "+point.ms+" ms"; circle.appendChild(title); }); });
  }

  function bindConfigurationForm() {
    var form = document.getElementById("configuration-form");
    if (!form) return;
    var override = form.querySelector('input[name="override_enabled"]');
    var positions = form.querySelector('.position-selector');
    if (override && positions) override.addEventListener("change", function () { positions.disabled = !override.checked; });
    var advancedToggle = document.getElementById("advanced-toggle");
    var advancedBody = document.getElementById("advanced-body");
    var advancedDialog = document.getElementById("advanced-warning");
    if (advancedToggle && advancedBody && advancedDialog) {
      advancedToggle.addEventListener("click", function () {
        if (!advancedBody.hidden) { advancedBody.hidden = true; advancedToggle.setAttribute("aria-expanded", "false"); }
        else advancedDialog.showModal();
      });
      advancedDialog.querySelector("[data-advanced-cancel]").addEventListener("click", function () { advancedDialog.close(); });
      advancedDialog.querySelector("[data-advanced-confirm]").addEventListener("click", function () { advancedDialog.close(); advancedBody.hidden = false; advancedToggle.setAttribute("aria-expanded", "true"); drawTimingChart(); });
    }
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

    var wifiToggle = form.querySelector('input[name="wifi_enabled"]');
    var wifiOffNote = document.getElementById("wifi-off-note");
    if (wifiToggle && wifiOffNote) {
      var syncWifiNote = function () { wifiOffNote.hidden = wifiToggle.checked; };
      wifiToggle.addEventListener("change", syncWifiNote);
      var wifiDialog = document.getElementById("wifi-warning");
      if (wifiDialog) wifiDialog.addEventListener("close", syncWifiNote);
      syncWifiNote();
    }
    var wifiPassword = document.getElementById("wifi-password");
    var wifiReveal = document.getElementById("wifi-reveal");
    if (wifiPassword && wifiReveal) {
      wifiReveal.addEventListener("click", function () {
        var show = wifiPassword.type === "password";
        wifiPassword.type = show ? "text" : "password";
        wifiReveal.setAttribute("aria-pressed", String(show));
        wifiReveal.setAttribute("aria-label", show ? "Hide password" : "Show password");
        wifiReveal.title = show ? "Hide password" : "Show password";
      });
      wifiPassword.addEventListener("input", function () {
        wifiPassword.setCustomValidity(/^[\x20-\x7e]{8,63}$/.test(wifiPassword.value) || !wifiPassword.value ? "" : "Use 8-63 printable ASCII characters.");
      });
    }

    if (page === "configuration-inputs") bindRemotePage();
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

  function bindRemotePage() {
    var pairButton = document.getElementById("pair-remote");
    var confirm = document.getElementById("pair-confirm");
    var progress = document.getElementById("pair-progress");
    var timeout = document.getElementById("pair-timeout");
    var sequence = null;
    var pairingBaseline = null;
    var latestPairingAttempt = null;
    var flashTimer = 0;
    if (!pairButton) return;
    pairButton.addEventListener("click", function () { confirm.showModal(); });
    confirm.querySelector("[data-pair-cancel]").addEventListener("click", function () { confirm.close(); });
    confirm.querySelector("[data-pair-next]").addEventListener("click", function () {
      confirm.close();
      pairingBaseline = latestPairingAttempt;
      fetch("/api/remote/pair", { method: "POST", cache: "no-store" }).then(function (response) {
        if (!response.ok) throw new Error("Remote receiver unavailable");
        progress.showModal();
      }).catch(function (error) { notice.hidden = false; notice.className = "notice"; notice.textContent = error.message; });
    });
    timeout.querySelector("[data-pair-ok]").addEventListener("click", function () { timeout.close(); });
    progress.addEventListener("cancel", function (event) { event.preventDefault(); });

    function flash(button) {
      window.clearTimeout(flashTimer);
      document.getElementById("remote-signal").classList.add("active");
      document.querySelectorAll("[data-remote-key]").forEach(function (key) { key.classList.toggle("active", Number(key.getAttribute("data-remote-key")) === button); });
      flashTimer = window.setTimeout(function () { document.getElementById("remote-signal").classList.remove("active"); document.querySelectorAll("[data-remote-key]").forEach(function (key) { key.classList.remove("active"); }); }, 600);
    }
    function poll() {
      request("/api/remote").then(function (status) {
        pairButton.disabled = !status.connected || status.pairing_state === "waiting";
        document.getElementById("remote-state").textContent = status.connected ? (status.paired ? "Paired" : "No remote paired") : "Receiver unavailable";
        document.getElementById("remote-id").textContent = status.paired ? "0x" + Number(status.remote_id).toString(16).toUpperCase().padStart(5, "0") : "Not paired";
        if (sequence !== null && status.frame_sequence !== sequence && status.last_button >= 1 && status.last_button <= 4) flash(status.last_button);
        sequence = status.frame_sequence;
        latestPairingAttempt = status.pairing_attempt;
        if (progress.open) {
          document.getElementById("pair-seconds").textContent = Math.max(0, Math.ceil(status.remaining_ms / 1000));
          var currentAttempt = status.pairing_attempt !== pairingBaseline;
          if (currentAttempt && status.pairing_state === "success") { progress.close(); notice.hidden = false; notice.className = "notice success"; notice.textContent = "Remote paired successfully."; }
          if (currentAttempt && status.pairing_state === "timed_out") { progress.close(); timeout.showModal(); }
        }
      }).catch(function () {}).then(function () { window.setTimeout(poll, 250); });
    }
    poll();
  }

  function renderDiagnostics(data) {
    function boardAge(value) {
      if (!value) return "Not recorded";
      var made = new Date(value + "T00:00:00");
      if (isNaN(made.getTime())) return "Unknown (" + value + ")";
      var days = Math.max(0, Math.floor((Date.now() - made.getTime()) / 86400000));
      var years = Math.floor(days / 365);
      var months = Math.floor((days % 365) / 30);
      if (years) return years + "y " + months + "m";
      if (months) return months + "m " + (days % 30) + "d";
      return days + "d";
    }
    function check(label, state, detail) {
      var names = { good: "Healthy", warn: "Warning", bad: "Fault", neutral: "Not supported" };
      return '<div class="health-row ' + state + '"><span class="health-dot"></span><span class="health-copy"><strong>' + escapeHtml(label) +
        '</strong><small>' + escapeHtml(detail) + '</small></span><span class="health-state">' + names[state] + '</span></div>';
    }
    function connected(label, supported, ok, detail) {
      if (!supported) return check(label, "neutral", "Not fitted on this board");
      return check(label, ok ? "good" : "bad", ok ? detail : "Not responding");
    }
    function fault(label, supported, expanderOk, active) {
      if (!supported) return check(label, "neutral", "Not fitted on this board");
      if (!expanderOk) return check(label, "bad", "Cannot read fault input");
      return check(label, active ? "bad" : "good", active ? "Fault signal active" : "Fault signal inactive");
    }
    function group(label, children) {
      return '<div class="health-group"><div class="health-group-title">' + escapeHtml(label) + '</div>' + children + '</div>';
    }
    var checks = "";
    checks += check("Controller loop", data.snapshot_age_ms <= 7000 ? "good" : "bad", data.snapshot_age_ms <= 7000 ? "Live data is updating" : "Live data is stale");
    checks += check("Battery input", data.battery_voltage_v > 0.05 ? "good" : "bad", Number(data.battery_voltage_v).toFixed(2) + " V" + (data.bench_mode ? " - bench mode" : ""));
    if (!data.hotspot_supported) checks += check("Hotspot temperature", "neutral", "Not fitted on this board");
    else checks += check("Hotspot temperature", data.hotspot_connected && data.hotspot_read_ok ? "good" : "bad", data.hotspot_connected && data.hotspot_read_ok ? data.hotspot_temperature : (data.hotspot_connected ? "Read failed" : "Sensor not connected"));
    if (data.ambient_supported) checks += check("Ambient temperature", data.ambient_connected && data.ambient_read_ok ? "good" : "bad", data.ambient_connected && data.ambient_read_ok ? data.ambient_temperature : (data.ambient_connected ? "Read failed" : "Sensor not connected"));
    checks += connected("Local I/O expander", data.local_expander_supported, data.local_expander_connected, "Responding");
    checks += connected("Fault I/O expander", data.fault_expander_supported, data.fault_expander_connected, "Responding");
    checks += connected("Remote-module I/O (PCA9536)", data.remote_module_supported, data.remote_module_io_connected, "Responding");
    checks += connected("Remote receiver (CC1101)", data.remote_module_supported, data.remote_module_radio_connected, "Responding");
    checks += fault("Illumination output", data.fault_expander_supported, data.fault_expander_connected, data.illumination_fault);
    checks += check("Runtime errors", data.new_error_since_boot ? "bad" : (data.error_count ? "warn" : "good"), data.new_error_since_boot ? "New error reported this boot" : (data.error_count ? number(data.error_count) + " stored error" + (data.error_count === 1 ? "" : "s") : "No stored errors"));
    checks += group("RH pop-up",
      fault("Motor driver", data.fault_expander_supported, data.fault_expander_connected, data.rh_motor_fault) +
      fault("Position sensing", data.fault_expander_supported, data.fault_expander_connected, data.rh_sense_fault) +
      check("State", data.rh_motion_locked_out ? "bad" : "good", data.rh_motion_locked_out ? "Firmware movement lockout active" : "No firmware movement lockout"));
    checks += group("LH pop-up",
      fault("Motor driver", data.fault_expander_supported, data.fault_expander_connected, data.lh_motor_fault) +
      fault("Position sensing", data.fault_expander_supported, data.fault_expander_connected, data.lh_sense_fault) +
      check("State", data.lh_motion_locked_out ? "bad" : "good", data.lh_motion_locked_out ? "Firmware movement lockout active" : "No firmware movement lockout"));
    var faulted = data.snapshot_age_ms > 7000 || data.battery_voltage_v <= 0.05 ||
      (data.hotspot_supported && (!data.hotspot_connected || !data.hotspot_read_ok)) ||
      (data.ambient_supported && (!data.ambient_connected || !data.ambient_read_ok)) ||
      (data.local_expander_supported && !data.local_expander_connected) ||
      (data.fault_expander_supported && !data.fault_expander_connected) ||
      (data.remote_module_supported && (!data.remote_module_io_connected || !data.remote_module_radio_connected)) ||
      data.rh_motor_fault || data.lh_motor_fault || data.rh_sense_fault || data.lh_sense_fault || data.illumination_fault ||
      data.rh_motion_locked_out || data.lh_motion_locked_out || data.new_error_since_boot;
    var warned = !faulted && data.error_count > 0;
    var summaryClass = faulted ? "bad" : (warned ? "warn" : "good");
    var summaryTitle = faulted ? "Board needs attention" : (warned ? "Board has warnings" : "Board is healthy");
    var summaryIcon = faulted ? "!" : (warned ? "!" : "\u2713");
    var summary = '<section class="health-summary ' + summaryClass + '"><span class="health-summary-icon">' + summaryIcon +
      '</span><span><strong>' + summaryTitle + '</strong><small>Current session ' + duration(data.session_runtime_s) + '</small></span></section>';
    var identity = panel("Board information", '<div class="data-list">' + row("Board serial", data.board_serial || "Not recorded") +
      row("Current runtime", duration(data.session_runtime_s)) + row("Total runtime", duration(data.total_runtime_s)) +
      row("Board age", boardAge(data.manufacture_date)) + '</div>');
    return summary + identity + panel("Health checks", '<div class="health-list">' + checks + '</div>', "Updated every 3 seconds");
  }

  function loadPage() {
    if (page === "home") return;
    document.getElementById("page-title").textContent = titles[page] || "Controller";
    if (page === "configuration") { content.innerHTML = renderConfiguration(); return; }
    if (page.indexOf("configuration-") === 0) {
      var back = document.querySelector(".back");
      if (back) { back.href = "/configuration"; back.textContent = "\u2039 Configuration"; }
      request("/api/configuration").then(function (data) { content.innerHTML = renderConfigurationPage(data); bindConfigurationForm(); }).catch(showError);
      return;
    }
    var paths = { statistics: "/api/statistics", manufacturing: "/api/manufacturing", errors: "/api/errors", diagnostics: "/api/diagnostics", firmware: "/api/status" };
    request(paths[page]).then(function (data) {
      if (notice) notice.hidden = true;
      if (page === "statistics") content.innerHTML = renderStatistics(data);
      if (page === "manufacturing") content.innerHTML = renderManufacturing(data);
      if (page === "errors") { content.innerHTML = renderErrors(data); bindErrorActions(); }
      if (page === "diagnostics") content.innerHTML = renderDiagnostics(data);
      if (page === "firmware") content.innerHTML = panel("Current firmware", '<div class="data-list">' + row("Version", data.firmware) + '<div class="data-row"><span>Build</span><output class="no-wrap">' + escapeHtml(data.build_timestamp) + '</output></div>' + row("Target board", data.board_id) + '</div>') + panel("Upload firmware", '<div class="empty">Web upload is not enabled yet.</div>');
    }).catch(showError);
  }

  loadPage();
  if (page === "diagnostics") setInterval(loadPage, 3000);
}());)JS";
}
