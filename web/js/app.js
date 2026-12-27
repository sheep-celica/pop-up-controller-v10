(function () {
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
    "diagnostic-recorder": "Diagnostic Recorder",
    firmware: "Firmware update",
    "configuration-pop-up": "Pop-up behavior",
    "configuration-adjustments": "LED settings",
    "configuration-inputs": "Remote inputs",
    "configuration-safety": "Safety",
    "configuration-power": "Power",
    "configuration-calibration": "Calibration",
    "calibration-battery-voltage": "Battery voltage calibration",
    "calibration-motor-current": "Motor current calibration",
    "calibration-controller-identity": "Controller identity configuration",
    "configuration-wifi": "Wi-Fi"
  };

  function escapeHtml(value) {
    var node = document.createElement("span");
    node.textContent = value === null || value === undefined || value === "" ? "-" : String(value);
    return node.innerHTML.replace(/"/g, "&quot;");
  }

  function portalFetch(path, options) {
    return fetch(path, options).then(function (response) {
      if (response.status === 403 && (overview || page.startsWith("calibration-") ||
          page === "configuration-calibration")) location.replace("/configuration");
      return response;
    });
  }

  var connection, retry;
  function lost() {
    if (!connection || retry) return;
    connection("Disconnected · readings stale");
    retry = setTimeout(function () {
      retry = null;
      connection("Reconnecting · readings stale");
      request("/api/status").catch(function () {});
    }, 5000);
  }

  function request(path) {
    var controller = new AbortController();
    var timer = setTimeout(function () { controller.abort(); }, 5000);
    return portalFetch(path, { cache: "no-store", signal: controller.signal }).then(function (response) {
      clearTimeout(timer);
      if (!response.ok) throw new Error("HTTP " + response.status);
      return response.json();
    }).then(function (data) {
      if (connection) {
        clearTimeout(retry);
        retry = null;
        connection("Connected");
      }
      return data;
    }).catch(function (error) { lost(); throw error; });
  }

  function badge(tone, text) {
    return '<span class="badge ' + tone + '">' + text + '</span>';
  }

  function emptyState(text) {
    return '<div class="empty">' + escapeHtml(text) + '</div>';
  }

  function actions(body) {
    return '<div class="action-row">' + body + '</div>';
  }

  function alertMessage(id, text) {
    return '<p id="' + id + '" class="notice"' + (text ? '>' + escapeHtml(text) : ' hidden>') + '</p>';
  }

  function progressBar(label, max, value) {
    return '<progress aria-label="' + escapeHtml(label) + '" max="' + Number(max) + '" value="' + Number(value) + '"></progress>';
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

  function preciseDuration(seconds) {
    seconds = Number(seconds || 0);
    var days = Math.floor(seconds / 86400);
    var hours = Math.floor((seconds % 86400) / 3600);
    var minutes = Math.floor((seconds % 3600) / 60);
    var remainder = Math.floor(seconds % 60);
    return [days && days + "d", hours && hours + "h", minutes && minutes + "min", remainder && remainder + "s"].filter(Boolean).join(" ") || "0s";
  }

  function showError(error) {
    if (notice) {
      notice.hidden = false;
      notice.textContent = error.name === "AbortError" ? "Controller request timed out." : "Could not load controller data: " + error.message;
    }
    if (content) content.innerHTML = '<section class="offline-state" aria-labelledby="offline-title"><span class="offline-icon" aria-hidden="true"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M5 8.5a11 11 0 0 1 14 0M8.5 12a6 6 0 0 1 7 0M12 16h.01M3 3l18 18"/></svg></span><span class="offline-copy"><strong id="offline-title">Controller unavailable</strong><small>Reconnect to the controller Wi-Fi, then reload this page.</small></span></section>';
  }

  function renderStatistics(stats) {
    var icons = {
      lifetime: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/></svg>',
      boot: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 3v9M6.5 5.7a9 9 0 1 0 11 0"/></svg>',
      runtime: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M9 3h6m-3 0v3m6.4 2.5 1.5-1.5M12 10v4l2.5 1.5"/><circle cx="12" cy="14" r="8"/></svg>',
      movement: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M7 20V4m-4 4 4-4 4 4m6-4v16m-4-4 4 4 4-4"/></svg>',
      inputs: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3 12h4l3-7 4 14 3-7h4"/></svg>'
    };
    function title(id, icon, label) { return '<h2 class="statistics-title" id="' + id + '">' + icon + label + '</h2>'; }
    function runtimeParts(seconds) {
      var minutes = Math.floor(Math.max(0, Number(seconds) || 0) / 60), hours = Math.floor(minutes / 60), mins = minutes % 60;
      return '<span>' + number(hours) + '<small>h</small></span> <span>' + number(mins) + '<small>m</small></span>';
    }
    function counter(label, value) { return '<div class="statistics-counter"><dt>' + label + '</dt><dd' + (Number(value) === 0 ? ' class="zero"' : '') + '>' + number(value) + '</dd></div>'; }
    function movementCell(value, isError) { return '<td' + (isError && Number(value) > 0 ? ' class="error-active"' : '') + '>' + escapeHtml(value) + '</td>'; }
    var lifetime = '<section class="panel statistics-panel" aria-labelledby="statistics-lifetime">' + title("statistics-lifetime", icons.lifetime, "Lifetime") +
      '<dl class="statistics-lifetime"><div class="statistics-metric"><dt><span class="statistics-metric-icon">' + icons.boot + '</span>Boot count</dt><dd>' + number(stats.boot_count) + '</dd></div>' +
      '<div class="statistics-metric"><dt><span class="statistics-metric-icon">' + icons.runtime + '</span>Total runtime</dt><dd>' + runtimeParts(stats.total_runtime_s) + '</dd></div></dl></section>';
    var movement = '<section class="panel statistics-panel" aria-labelledby="statistics-movement">' + title("statistics-movement", icons.movement, "Pop-up movement") +
      '<table class="statistics-movement"><thead><tr><th scope="col">Statistic</th><th scope="col">RH pop-up</th><th scope="col">LH pop-up</th></tr></thead><tbody>' +
      '<tr><th scope="row">Cycles</th>' + movementCell(number(stats.rh_cycles)) + movementCell(number(stats.lh_cycles)) + '</tr>' +
      '<tr><th scope="row">Movement time</th>' + movementCell(duration(stats.rh_move_time_ms / 1000)) + movementCell(duration(stats.lh_move_time_ms / 1000)) + '</tr>' +
      '<tr><th scope="row">Lifetime errors</th>' + movementCell(number(stats.rh_errors), true) + movementCell(number(stats.lh_errors), true) + '</tr></tbody></table></section>';
    var inputs = '<section class="panel statistics-panel" aria-labelledby="statistics-inputs">' + title("statistics-inputs", icons.inputs, "Inputs") + '<div class="statistics-input-groups"><dl>' +
      counter("RH button", stats.rh_button_presses) + counter("LH button", stats.lh_button_presses) + counter("Both button", stats.bh_button_presses) + counter("Toggle button", stats.toggle_button_presses) +
      '</dl><dl>' + counter("Remote 1", stats.remote_1_presses) + counter("Remote 2", stats.remote_2_presses) + counter("Remote 3", stats.remote_3_presses) + counter("Remote 4", stats.remote_4_presses) + '</dl></div></section>';
    return '<div class="statistics-page">' + lifetime + movement + inputs + '</div>';
  }

  function renderManufacturing(data) {
    return panel("Production identity", '<div class="data-list">' + row("Status", data.locked ? "Provisioned and locked" : "Not provisioned") +
      row("Manufacture date", data.manufacture_date) + row("Product serial", data.serial_number) + row("Board serial", data.board_serial) +
      row("Board revision", data.board_revision) + row("Intended car", data.car_model) + row("Initial firmware", data.initial_firmware) +
      row("Compiled board", data.compiled_board) + row("Wi-Fi unique ID", data.unique_id) + '</div>') + renderDataExport();
  }

  function renderDataExport() {
    return panel("Controller data export", '<button class="button primary" type="button" data-export-controller>Download JSON export</button>');
  }

  function bindDataExport() {
    document.querySelectorAll("[data-export-controller]").forEach(function (button) {
      button.addEventListener("click", function () {
        button.disabled = true;
        var link = document.createElement("a");
        link.href = "/api/export?generated_at=" + encodeURIComponent(new Date().toISOString());
        link.hidden = true;
        document.body.appendChild(link);
        link.click();
        link.remove();
        window.setTimeout(function () { button.disabled = false; }, 1000);
      });
    });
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

  var testing = location.search === "?test";
  var overview = testing || location.search === "?production";

  async function shipmentTest(config) {
    var identity = await request("/api/calibration/controller-identity");
    var names = ["OFF", "HOLD", "HEAD", "RH", "LH", "BH", "Toggle", "Sleepy eye toggle",
      "Remote 1", "Remote 2", "Remote 3", "Remote 4"];
    var checks = [identity.locked && identity.board_serial && identity.serial_number &&
      identity.manufacture_date && identity.board_revision && identity.car_model,
      config.battery_calibrated].concat([config.rh_current_scale, config.lh_current_scale].map(function (scale) {
        return Number.isFinite(scale) && scale > 0 && scale !== 1;
      }));
    function badge(id) { return '<small class="badge" id="' + id + '">?</small>'; }
    function section(title, body) {
      return '<section class="calibration-section"><h2>' + title + '</h2>' + body + '</section>';
    }
    function table(title, start, end) {
      return section(title, '<div class="calibration-table-wrap"><table><thead><tr><th>Input</th><th>Detected</th><th>Wake</th></tr></thead><tbody>' +
        names.slice(start, end).map(function (name, i) {
          var n = start + i;
          return '<tr><th scope="row">' + name + '</th><td>' + badge("d"+n) + '</td><td>' +
            (n ? badge("w"+n) : "&mdash;") + '</td></tr>';
        }).join("") + '</tbody></table></div>');
    }
    document.getElementById("page-title").textContent = "Pre-shipment test";
    document.querySelector(".breadcrumb a").href = "/configuration?production";
    document.getElementById("parent-title").textContent = "Manufacturing";
    document.querySelector(".breadcrumb [aria-current]").textContent = "Test";
    content.innerHTML = '<div class="calibration-page">' +
      '<div class="section-title"><div><h2>Test progress</h2><strong id="score" aria-live="polite"></strong></div>' +
      '<button class="button" id="restart">Restart test</button></div>' +
      section("Manufacturing and calibration", '<div class="data-list">' +
        ["Manufacturing data", "Battery voltage", "RH current scale", "LH current scale"].map(function (label,i) {
          return '<div class="data-row"><span>' + label + '</span>' + badge("c"+i) + '</div>';
        }).join("") + '</div>') + table("Light switch",0,3) + table("Physical buttons",3,8) +
      section("Sleepy eye knob", '<p>Pause at each position until it turns green.</p><div class="title-row">' + Array.from({length:7}, function (_,i) {
        return badge("k"+i);
      }).join("") + '</div><p id="knob"></p>') +
      table("Remote buttons",8,12) +
      '<a class="button" id="finish" hidden href="/configuration-calibration#shipment-finalization-title">Finalization &rsaquo;</a></div>';
    document.getElementById("restart").onclick = function () { location.reload(); };
    function render(s) {
      var passed = 0;
      function mark(id, ok, failed, label) {
        var el = document.getElementById(id);
        el.className = "badge" + (ok ? " good" : failed ? " bad" : "");
        el.textContent = label || (ok ? "Pass" : failed ? "Retry" : "?");
        if (ok) passed++;
      }
      checks.forEach(function (ok,i) { mark("c"+i, ok, !ok, ok ? "Pass" : "Check"); });
      names.forEach(function (_,i) {
        var bit = 1 << i;
        mark("d"+i, s.detected & bit);
        if (i) mark("w"+i, s.wake & bit, s.detected & bit);
      });
      for (var i=0; i<7; i++) mark("k"+i, s.positions & (1<<i), false, i+1);
      document.getElementById("knob").textContent = "Current position " + (s.position < 7 ? s.position+1 : "-") +
        " - " + s.positions.toString(2).replace(/0/g,"").length + " / 7 detected";
      var done = passed === 34;
      var score = document.getElementById("score");
      score.className = done ? "badge good" : "";
      score.textContent = done ? "All 34 checks passed" : passed + " / 34 checks passed";
      document.getElementById("finish").hidden = !done;
    }
    var restart = true;
    async function poll() {
      if (document.hidden) return;
      try {
        var response = await portalFetch("/api/manufacturing/test", {method:"POST",
          body:new URLSearchParams(restart ? {restart:"1"} : {}), signal:AbortSignal.timeout(4000)});
        if (!response.ok) throw new Error("HTTP " + response.status);
        render(await response.json());
        restart = false;
      } catch (_) {
        document.getElementById("score").className = "badge bad";
        document.getElementById("score").textContent = "Disconnected - results stale";
        document.getElementById("finish").hidden = true;
      }
      setTimeout(poll, 250);
    }
    poll();
  }

  async function checkAccess() {
    var entry = document.getElementById("production");
    if (entry) entry.remove();
    try {
      var config = await request("/api/configuration");
      if (testing) {
        if (!config.manufacturing_access || config.shipment_mode) return location.replace("/configuration");
        return await shipmentTest(config);
      }
      if (config.manufacturing_access !== true) return;
      if (!overview) {
        content.querySelector(".config-nav-list:last-child").insertAdjacentHTML("beforeend",
          '<a id="production" class="config-nav-item title-row" href="/configuration?production">Manufacturing overview &#8250;</a>');
        return;
      }
      var [identity, diagnostics, shipment] = await Promise.all(
        ["calibration/controller-identity", "diagnostics", "shipment-finalization"].map(function (path) {
          return request("/api/" + path).catch(function () { return {}; });
        }));
      config = await request("/api/configuration");
      if (config.manufacturing_access !== true) return;
      function row(path, label, status) {
        return '<a class="config-nav-item title-row" href="/' + path + '">' + label +
          '<small>' + (status || "Unavailable") + '</small></a>';
      }
      function state(value, yes, no) { return value === true ? yes : value === false ? no : ""; }
      var calibration = "configuration-calibration#";
      document.querySelector(".breadcrumb a").href = "/configuration";
      document.getElementById("parent-title").textContent = "Configuration";
      document.querySelector(".breadcrumb [aria-current]").textContent = "Manufacturing";
      document.getElementById("page-title").textContent = "Overview";
      document.querySelector(".config-heading").insertAdjacentHTML("beforeend", '<small class="badge">Manufacturing</small>');
      content.innerHTML = '<nav class="config-overview" aria-label="Production"><h2>Production checks</h2><div class="config-nav-list">' +
        row("calibration/controller-identity", "Identity", state(identity.locked, "Complete · locked", "Pending")) +
        row("calibration/battery-voltage", "Battery voltage", state(config.battery_calibrated, "Complete", "Pending")) +
        row("calibration/motor-current", "Motor current", "Manual check") +
        row(calibration + "timing-calibration-title", "Timing", config.rh_timing && config.lh_timing ?
          (config.rh_timing.length && config.lh_timing.length ? "Review samples" : "Pending") : "") +
        row("diagnostics", "Diagnostics", "Manual check") +
        row("configuration-inputs", "Remote", state(diagnostics.remote_module_installed, "Manual check", "Not applicable")) +
        row("manufacturing", "Data export", "Verify file") +
        '</div><h2>Shipment</h2><div class="config-nav-list">' +
        (config.shipment_mode ? "" : row("configuration?test", "Pre-shipment test", "Start")) +
        row(calibration + "shipment-finalization-title", "Finalization", config.shipment_mode ? "Complete" :
          shipment.status === "failed" ? "Failed" : shipment.status ? "Pending" : "") + '</div></nav>';
    } catch (error) { if (testing) showError(error); }
  }

  if (page === "configuration" || page === "configuration-calibration" || page.startsWith("calibration-")) {
    window.addEventListener("pageshow", function (event) { if (event.persisted) location.reload(); });
    document.addEventListener("visibilitychange", function () {
      if (document.hidden) return;
      if (testing) return location.reload();
      if (page === "configuration" && !overview) return checkAccess();
      if (page === "configuration-calibration" && !document.getElementById("shipment-finalization-open")) return;
      request("/api/configuration").then(function (data) {
        if (data.manufacturing_access !== true) location.replace("/configuration");
      }).catch(function () { location.replace("/configuration"); });
    });
  }

  function renderConfiguration() {
    var icons = {
      "pop-up": '<svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="8"/><path class="config-icon-fill" d="M12 4a8 8 0 0 0 0 16Z"/></svg>',
      adjustments: '<svg viewBox="0 0 24 24"><path d="M4 7h10m4 0h2M4 17h2m4 0h10"/><circle cx="16" cy="7" r="2"/><circle cx="8" cy="17" r="2"/></svg>',
      inputs: '<svg viewBox="0 0 24 24"><path d="M4 8h15m-4-4 4 4-4 4M20 16H5m4-4-4 4 4 4"/></svg>',
      safety: '<svg viewBox="0 0 24 24"><path d="m12 2 8 3v7q0 6-8 10-8-4-8-10V5zM12 8v4m0 4h.01"/></svg>',
      power: '<svg viewBox="0 0 24 24"><path d="M12 3v9M7 6a8 8 0 1 0 10 0"/></svg>',
      calibration: '<svg viewBox="0 0 24 24"><rect x="4" y="4" width="16" height="16" rx="3"/><path d="M4 12h4l2 3 4-6 2 3h4"/></svg>',
      wifi: '<svg viewBox="0 0 24 24"><path d="M5 10.5a12 12 0 0 1 14 0M8 13.5a7.5 7.5 0 0 1 8 0M10.8 16.4a3.3 3.3 0 0 1 2.4 0"/><circle class="config-icon-fill" cx="12" cy="19" r="1"/></svg>'
    };
    var chevron = '<svg class="config-chevron" aria-hidden="true" viewBox="0 0 24 24"><path d="m9 6 6 6-6 6"/></svg>';
    function group(label, keys) {
      return '<h2>' + label + '</h2><div class="config-nav-list">' + keys.map(function (key) {
        var route = "configuration-" + key;
        return '<a class="config-nav-item" href="/' + route + '"><span class="config-icon-tile" aria-hidden="true">' +
          icons[key] + '</span>' + titles[route] + chevron + '</a>';
      }).join("") + '</div>';
    }
    var navigation = '<nav class="config-overview" aria-label="Configuration areas">' +
      group("Behavior &amp; inputs", ["pop-up", "adjustments", "inputs"]) +
      group("Controller settings", ["safety", "power", "calibration", "wifi"]) + '</nav>';
    var danger = '<section class="factory-reset-zone" aria-labelledby="factory-reset-title"><h2 id="factory-reset-title">Danger zone</h2><div><strong>Reset to default settings</strong><button class="button danger" id="factory-reset-open" type="button">Factory reset</button></div></section>' +
      '<dialog id="factory-reset-dialog"><form method="dialog"><h2 id="reset-title">Reset settings?</h2><p id="reset-details" role="status"></p><label class="field"><span>Type RESET to continue</span><input id="factory-reset-confirmation" type="text" autocomplete="off" autocapitalize="characters" spellcheck="false"></label><div class="dialog-actions"><button class="button ghost" value="cancel" type="submit">Cancel</button><button class="button danger" id="factory-reset-confirm" value="default" type="button" disabled>Factory reset</button></div></form></dialog>';
    return navigation + danger;
  }

  function bindFactoryReset() {
    var open = document.getElementById("factory-reset-open"), dialog = document.getElementById("factory-reset-dialog"), input = document.getElementById("factory-reset-confirmation"), confirm = document.getElementById("factory-reset-confirm");
    if (!open || !dialog || !input || !confirm) return;
    var details = document.getElementById("reset-details"), title = document.getElementById("reset-title"), mode;
    open.addEventListener("click", async function () {
      mode = null;
      input.value = "";
      input.disabled = confirm.disabled = open.disabled = true;
      title.textContent = "Reset settings?";
      details.textContent = "Checking shipment data...";
      dialog.showModal();
      try {
        var response = await fetch("/api/factory-reset", { cache: "no-store" });
        var data = await response.json();
        if (!response.ok || (data.mode !== "shipment" && data.mode !== "settings")) throw new Error();
        mode = data.mode;
        title.textContent = mode === "shipment" ? "Restore shipment settings?" : "Reset customer settings?";
        details.textContent = (mode === "shipment"
          ? "Clears configuration, learned timing, errors and diagnostics. Restores shipment Wi-Fi credentials, remote pairing, manufacturing data and electrical calibration."
          : "No valid shipment record was found. Clears customer settings and learned timing. Keeps current Wi-Fi credentials, remote pairing, manufacturing data, electrical calibration, errors and diagnostics.") +
          " Lifetime statistics are preserved. Wi-Fi will be enabled after restart.";
        input.disabled = false;
        input.focus();
      } catch (error) {
        details.textContent = "Could not check shipment data. Close this dialog and try again.";
      } finally { open.disabled = false; }
    });
    input.addEventListener("input", function () { confirm.disabled = !mode || input.value !== "RESET"; });
    confirm.addEventListener("click", async function () {
      if (!mode || input.value !== "RESET") return;
      var body = new URLSearchParams();
      body.set("confirmation", input.value);
      body.set("mode", mode);
      input.disabled = confirm.disabled = open.disabled = true;
      dialog.close();
      notice.hidden = false;
      notice.className = "notice";
      notice.textContent = "Reset in progress. Keep the controller powered.";
      try {
        var response = await fetch("/api/factory-reset", { method: "POST", body: body, cache: "no-store" });
        var result = await response.json();
        if (!response.ok || !result.complete) {
          notice.textContent = result.error || "Reset could not be confirmed.";
          open.disabled = false;
          return;
        }
        notice.className = "notice success";
        notice.textContent = "Reset complete. After restart, reconnect using " +
          (mode === "shipment" ? "the shipment Wi-Fi credentials." : "your current Wi-Fi credentials.");
      } catch (error) {
        notice.textContent = "Connection lost. Check the controller after reconnecting to verify the reset.";
        open.disabled = false;
      }
    });
  }

  function checkbox(name, label, checked, description) {
    return '<label class="toggle-row"><span><strong>' + label + '</strong>' + (description ? '<small>' + description + '</small>' : '') + '</span><input name="' + name + '" type="checkbox"' + (checked ? ' checked' : '') + '></label>';
  }

  function input(name, label, value, type, min, max, step, description, unit) {
    var field = '<input name="' + name + '" type="' + (type || 'number') + '" value="' + escapeHtml(value) + '"' +
      (min !== undefined ? ' min="' + min + '"' : '') + (max !== undefined ? ' max="' + max + '"' : '') + (step ? ' step="' + step + '"' : '') + ' required>';
    if (unit) field = '<span class="number-box"><span>' + unit + '</span>' + field + '</span>';
    return '<label class="field"><span class="field-copy"><strong>' + label + '</strong>' + (description ? '<small>' + description + '</small>' : '') + '</span>' + field + '</label>';
  }

  function remoteActionSelect(index, selected) {
    var labels = ["No action", "Wink right", "Wink left", "Wink both", "Toggle sleepy-eye mode"];
    return '<label class="remote-mapping"><span class="remote-tag">' + "ABCD"[index] + '</span><span>Button ' + "ABCD"[index] + '</span><select name="action' + (index + 1) + '" aria-label="Action for button ' + "ABCD"[index] + '">' + labels.map(function (label, value) { return '<option value="' + value + '"' + (Number(selected) === value ? ' selected' : '') + '>' + label + '</option>'; }).join("") + '</select></label>';
  }

  function remoteConfiguration(data) {
    var actions = data.remote_actions || [1, 2, 3, 4];
    var mappings = '<div class="remote-mappings"><h3>Button assignments</h3>' + actions.map(function (action, index) { return remoteActionSelect(index, action); }).join("");
    var keys = "ABCD".split("").map(function (letter, index) { return '<span class="remote-key remote-key-' + (index + 1) + '" data-remote-key="' + (index + 1) + '">' + letter + '</span>'; }).join("");
    var preview = '<div class="remote-layout"><div class="remote-preview" aria-label="Four-button remote control"><div class="remote-body">' + keys;
    if (!data.remote_module_supported) {
      return preview + '<div class="remote-id">Externally paired</div></div><div class="remote-state" id="remote-state">Checking receiver...</div></div>' + mappings +
        '<section class="remote-signals"><h3>Signals</h3><div class="remote-signal-row"><span>Button activity</span><span class="remote-signal-indicator" id="remote-signal" role="status" aria-label="No remote signal"></span></div><p>Pair the transmitter on the external receiver. Only recognized button presses appear here.</p></section></div></div>';
    }
    return preview + '<div class="remote-id">REMOTE ID<br><strong id="remote-id">Checking...</strong></div></div><div class="remote-state" id="remote-state">Checking receiver...</div><button class="button" id="pair-remote" type="button" disabled>Pair remote</button></div>' + mappings +
      '<section class="remote-signals" aria-labelledby="remote-signals-title"><h3 id="remote-signals-title">Signals</h3><div class="remote-signal-row"><span>Remote signal presence</span><span class="remote-signal-indicator" id="remote-signal" role="status" aria-label="No remote signal"></span></div><p>If this section is active, but none of the buttons light up, it means that an unpaired remote is transmitting signal.</p></section></div></div>' +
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

  function popUpTimingTable(side, title, points) {
    var rows = (points || []).map(function (point) {
      return '<tr class="timing-data-row" data-timing-voltage="' + Number(point.voltage_v) + '" data-timing-ms="' + Number(point.down_time_ms) + '"><td>' + Number(point.voltage_v).toFixed(1) + ' V</td><td>' + number(point.samples) +
        '</td><td>' + number(point.down_time_ms) + ' ms</td><td><button class="timing-delete-row" type="button" data-timing-side="' + side + '" data-timing-dv="' + Math.round(Number(point.voltage_v) * 10) + '" aria-label="Delete ' + title + ' ' + Number(point.voltage_v).toFixed(1) + ' V row">&times;</button></td></tr>';
    }).join("");
    if (!rows) rows = '<tr><td colspan="4" class="timing-empty">No samples</td></tr>';
    return '<div class="timing-table-wrap"><table data-timing-side="' + side + '"><caption>' + title + '</caption><thead><tr><th>Voltage</th><th>Samples</th><th>Time to go down</th><th aria-label="Delete row"></th></tr></thead><tbody>' + rows + '</tbody></table></div>';
  }

  function sourceSelector(software, label) {
    if (software === undefined) return "";
    return '<label class="power-parameter"><span class="power-setting-title">' + label + ' source</span><select name="source">' +
      '<option value="pot">Potentiometer</option><option value="software"' + (software ? " selected" : "") + '>Software</option></select></label>';
  }

  function paintSlider (slider) {
    var value = Number(slider.value), min = Number(slider.min), max = Number(slider.max);
    var percent = 100 * (value - min) / (max - min);
    var origin = min < 0 && max > 0 ? 100 * -min / (max - min) : 0;
    slider.style.setProperty("--fill-start", Math.min(origin, percent) + "%");
    slider.style.setProperty("--fill-end", Math.max(origin, percent) + "%");
  }

  function bindAlignment(slider, output) {
    var sync = function () {
      var value = Number(slider.value);
      var direction = value < 0 ? "less open" : "more open";
      output.textContent = value === 0 ? "Centered" : (value > 0 ? "+" : "\u2212") + Math.abs(value) + " ms";
      output.setAttribute("data-centered", String(value === 0));
      slider.setAttribute("aria-valuetext", value === 0 ? "Centered" : Math.abs(value) + " milliseconds, " + direction);
      paintSlider(slider);
    };
    slider.addEventListener("input", sync);
    sync();
  }

  function alignmentSlider(name, title, value) {
    return '<div class="adjustment-row"><div class="adjustment-heading"><label for="' + name + '">' + title + '</label><output data-adjustment-output="' + name + '"></output></div>' +
      '<input class="adjustment-slider" id="' + name + '" name="' + name + '" type="range" min="-50" max="50" step="1" value="' + Number(value || 0) + '">' +
      '<div class="adjustment-scale" aria-hidden="true"><span>Less open</span><span>Centered</span><span>More open</span></div></div>';
  }

  function disclosure(id, target, label, extra) {
    return '<button class="advanced-heading' + (extra || "") + '" id="' + id + '" type="button" aria-expanded="false" aria-controls="' + target + '"><svg class="advanced-icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" aria-hidden="true"><path d="M4 6h16M4 12h16M4 18h16"/><circle cx="8" cy="6" r="2"/><circle cx="16" cy="12" r="2"/><circle cx="10" cy="18" r="2"/></svg><span>' + escapeHtml(label) + '</span><svg class="advanced-chevron" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="m6 9 6 6 6-6"/></svg></button>';
  }

  function popUpConfiguration(data) {
    var queue = '<section class="panel adjustments-panel popup-alignment-panel advanced-section"><h2>Wink queue</h2>' +
      checkbox("wink_queue_enabled", "Enable wink queue", data.wink_queue_enabled, "Queue extra winks while a wink is in progress.") +
      '<fieldset>' + input("max_queued_winks", "Maximum queued winks", data.max_queued_winks, "number", 0, 5, 1, "The amount of winks that can be queued at a time.") + '</fieldset></section>';
    var basics = checkbox("override_enabled", "Use fixed sleepy-eye position", data.sleepy_override_enabled, "Overrides the sleepy eye controls position switch.") + positionSelector(data.sleepy_override_position, !data.sleepy_override_enabled);
    var alignment = '<section class="panel adjustments-panel popup-alignment-panel"><h2>Sleepy-eye alignment</h2><p>Fine-tune each pop-up if the two sides do not sit evenly. Changes apply the next time sleepy-eye mode moves the pop-ups.</p>' +
      sourceSelector(data.rh_software, "RH offset") + alignmentSlider("rh_offset_ms", "RH pop-up", data.rh_sleepy_eye_offset_ms) + alignmentSlider("lh_offset_ms", "LH pop-up", data.lh_sleepy_eye_offset_ms) +
      '<div class="alignment-actions"><button class="button ghost" id="reset-alignment" type="button"><svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M3 12a9 9 0 1 1 2.6 6.4M3 12V5m0 7h7"/></svg>Center both</button></div></section>';
    var advanced = '<section class="advanced-panel">' + disclosure("advanced-toggle", "advanced-body", "Advanced") +
      '<div class="advanced-body" id="advanced-body" hidden>' +
      input("head_delay_ms", "Stable HEAD delay", data.light_switch_head_delay_ms, "number", 100, 5000, 1, "Time the light-switch must remain in the HEAD position to be acknowledged.", "ms") +
      input("off_delay_ms", "Stable OFF delay", data.light_switch_off_delay_ms, "number", 100, 5000, 1, "Time the light-switch must remain in the OFF position to be acknowledged.", "ms") +
      input("sensing_debounce_ms", "Pop-up sensing de-bounce time", data.sensing_debounce_ms, "number", 0, 50, 1, "How long the position signal has to remain stable to be acknowledged.", "ms") +
      input("sensing_delay_us", "Pop-up sensing multiplex delay", data.sensing_delay_us, "number", 0, 5000, 1, "How long the controller waits for the position output to stabilize.", "\u00b5s") +
      '</div></section>' +
      '<dialog id="advanced-warning"><h2>Advanced settings</h2><p>This section is not intended for regular users. Contact <a href="mailto:sheep.celica@gmail.com">sheep.celica@gmail.com</a> before changing these settings.</p><div class="dialog-actions"><button class="button ghost" data-advanced-cancel type="button">Cancel</button><button class="button primary" data-advanced-confirm type="button">Continue</button></div></dialog>';
    return '<form id="configuration-form" class="config-form popup-config-form" data-action="sleepy">' + queue + '<section class="panel popup-main-panel" aria-label="Pop-up behavior settings">' + basics + '</section>' + alignment + advanced + '<button class="button primary wide" type="submit">Save configuration</button></form>';
  }

  function safetyConfiguration(data) {
    var warningIcon = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M10.3 4.2 2.5 18a2 2 0 0 0 1.7 3h15.6a2 2 0 0 0 1.7-3L13.7 4.2a2 2 0 0 0-3.4 0Z"/><path d="M12 9v4m0 4h.01"/></svg>';
    var settings = '<section class="panel safety-main-panel" aria-label="Headlight safety and pop-up timeout">' +
      '<div class="safety-row"><div><label class="safety-title" for="sleepy-headlights">Allow sleepy-eyes with headlights on</label><p class="safety-warning">' + warningIcon + '<span>Warning - this is unsafe as it overrides the light-switch stalk inputs.</span></p></div><input class="safety-switch" id="sleepy-headlights" name="sleepy_headlights" type="checkbox"' + (data.sleepy_headlights ? ' checked' : '') + '></div>' +
      '<div class="safety-row"><div><label class="safety-title" for="remote-headlights">Remote inputs with headlights on</label><p class="safety-warning">' + warningIcon + '<span>Warning - remote signals could unexpectedly control the pop-ups while you are driving.</span></p></div><input class="safety-switch" id="remote-headlights" name="remote_headlights" type="checkbox"' + (data.remote_headlights ? ' checked' : '') + '></div>' +
      '<div class="safety-row timeout-row"><div><label class="safety-title" for="pop-up-timeout">Pop-up timeout</label><p class="safety-description">Stops motor operation if the target position is not reached in time.</p></div><div class="timeout-field"><div class="inline-field"><input id="pop-up-timeout" name="timeout_ms" type="number" min="1000" max="5000" step="1" value="' + escapeHtml(data.pop_up_timeout_ms) + '" required><span>ms</span></div></div></div></section>';
    var stall = '<section class="panel stall-panel"><header class="stall-heading"><div><label class="stall-title" for="stall-enabled">Motor stall protection</label><p class="safety-description">Stops motor operation when excessive current persists.</p></div><input class="safety-switch" id="stall-enabled" name="stall_enabled" type="checkbox"' + (data.stall_enabled ? ' checked' : '') + (data.stall_supported ? '' : ' disabled') + '></header>' +
      disclosure("stall-expand", "stall-fields", "Stall protection settings", " stall-expand") +
      '<fieldset class="stall-fields" id="stall-fields" hidden' + (data.stall_enabled && data.stall_supported ? '' : ' disabled') + '><label class="stall-parameter"><span><b>Current threshold</b><small>Motor current above which a stall may be detected.</small></span><span class="inline-field"><input name="current_a" type="number" min="0.1" step="0.1" value="' + escapeHtml(data.stall_current_a) + '" required><span>A</span></span></label><label class="stall-parameter"><span><b>Trip duration</b><small>Time the current must exceed the threshold.</small></span><span class="inline-field"><input name="duration_ms" type="number" min="1" step="1" value="' + escapeHtml(data.stall_duration_ms) + '" required><span>ms</span></span></label><label class="stall-parameter"><span><b>Startup blanking</b><small>Ignores stall detection during the initial motor startup.</small></span><span class="inline-field"><input name="blanking_ms" type="number" min="0" step="1" value="' + escapeHtml(data.stall_blanking_ms) + '" required><span>ms</span></span></label></fieldset></section>';
    var dialogs = confirmationDialog("sleepy-safety-warning", "Safety warning", "This disables a safety restriction and could result in an unexpected loss of visibility at night. Only continue if you understand the risk.", "Continue") + confirmationDialog("remote-safety-warning", "Safety warning", "Allowing remote commands with headlights on could cause unintended headlight movement and loss of visibility. Only continue if you understand the risk.", "Continue") + confirmationDialog("stall-disable-warning", "Safety warning", "Disabling motor stall protection removes the current-based protection against a blocked motor. The pop-up timeout remains active.", "Continue") + '<dialog id="stall-settings-warning"><h2>Stall protection settings</h2><p>Do not change the stall related settings without contacting me first at <a href="mailto:sheep.celica@gmail.com">sheep.celica@gmail.com</a>. Raising the current above 5 A may cause the protection to stop working.</p><div class="dialog-actions"><button class="button ghost" data-stall-cancel type="button">Cancel</button><button class="button primary" data-stall-confirm type="button">Continue</button></div></dialog>';
    return '<form id="configuration-form" class="config-form safety-config-form" data-action="safety">' + settings + stall + '<button class="button primary wide" type="submit">Save configuration</button></form>' + dialogs;
  }

  function bindBrightnessPreview(slider, source) {
    var pending = false, busy = false, nextSend = 0, timer;
    function send() {
      if (busy || !pending) return;
      var delay = nextSend - performance.now();
      if (delay > 0) {
        clearTimeout(timer);
        timer = setTimeout(send, delay);
        return;
      }
      pending = false;
      busy = true;
      nextSend = performance.now() + 100;
      var body = new URLSearchParams();
      if (slider.disabled) body.set("source", "pot");
      else body.set("brightness_percent", slider.value);
      portalFetch("/api/led/preview", { method: "POST", body: body })
        .catch(function () { /* Preview is optional and independent of Save. */ })
        .finally(function () { busy = false; send(); });
    }
    function preview() { pending = true; send(); }
    // Pot polling dispatches synthetic input events on the disabled slider.
    slider.addEventListener("input", function () { if (!slider.disabled) preview(); });
    if (source) source.addEventListener("change", function () { if (slider.disabled) preview(); });
    preview();
  }

  function adjustmentsConfiguration(data) {
    var brightness = '<section class="panel adjustments-panel"><h2>Illumination</h2>' + sourceSelector(data.led_software, "LED brightness") + '<div class="adjustment-row"><div class="adjustment-heading"><label for="brightness-percent">LED brightness</label><output id="brightness-output">' + Number(data.illumination_brightness_percent) + '%</output></div>' +
      '<input class="adjustment-slider" id="brightness-percent" name="brightness_percent" type="range" min="0" max="100" step="1" value="' + Number(data.illumination_brightness_percent) + '"><div class="adjustment-scale" aria-hidden="true"><span>Off</span><span>Full</span></div></div></section>';
    return '<form id="configuration-form" class="config-form adjustments-form" data-action="adjustments">' + brightness + '<button class="button primary wide" type="submit">Save LED settings</button></form>';
  }

  function wifiConfiguration(data) {
    var body = '<div class="wifi-setting">' + checkbox("wifi_enabled", "Enable Wi-Fi portal", data.wifi_enabled !== false) +
      '<p class="wifi-description">Allows access to the controller\'s web interface.</p><p class="wifi-off-note" id="wifi-off-note" hidden>Wi-Fi will be disabled after the controller restarts.</p></div>' +
      '<dl class="wifi-identity"><div><dt>SSID</dt><dd>' + escapeHtml(data.ssid || "Pop-up Controller") +
      '</dd></div><div><dt>Hostname</dt><dd>controller.local</dd></div></dl>' +
      '<div class="wifi-password-setting"><label for="wifi-password"><strong>Wi-Fi password</strong></label><p>Set a new password for the controller\'s Wi-Fi network.</p>' +
      '<div class="wifi-password-field"><input id="wifi-password" name="wifi_password" type="password" placeholder="Enter new password" autocomplete="new-password" autocapitalize="none" spellcheck="false" minlength="8" maxlength="63" aria-describedby="wifi-password-hint">' +
      '<button class="wifi-reveal" id="wifi-reveal" type="button" aria-label="Show password" aria-pressed="false" title="Show password"><span aria-hidden="true">◉</span></button></div>' +
      '<small id="wifi-password-hint">8-63 printable ASCII characters. Leave empty to keep the current password.</small></div>';
    var split = body.indexOf('<div class="wifi-password-setting">');
    var access = body.slice(0, split);
    var security = body.slice(split);
    return '<form id="configuration-form" class="config-form wifi-config-form" data-action="wifi"><section class="panel wifi-connectivity-panel" aria-labelledby="wifi-access-title"><header class="power-section-head"><h2 id="wifi-access-title">Portal access</h2></header>' + access + '</section><section class="panel wifi-security-panel" aria-labelledby="wifi-security-title"><header class="power-section-head"><h2 id="wifi-security-title">Network security</h2></header>' + security + '</section><button class="button primary wide" type="submit">Save configuration</button></form>' + confirmationDialog("wifi-warning", "Disable Wi-Fi portal?", "The Wi-Fi will be disabled after next reboot. The only way to enable it will be to factory reset the controller by holding down the debug button for over 10 seconds.", "Disable Wi-Fi");
  }

  function powerConfiguration(data) {
    var total = Math.max(0, Number(data.idle_timeout_s) || 0);
    var days = Math.floor(total / 86400);
    var hours = Math.floor((total % 86400) / 3600);
    var seconds = total % 3600;
    var dutyOptions = ["12.50%", "6.25%", "3.125%", "1.563%", "0.781%", "0.391%", "0.195%"].map(function (label, index) {
      return '<option value="' + index + '"' + (Number(data.remote_sleep_rx_time) === index ? ' selected' : '') + '>' + label + '</option>';
    }).join("");
    var remote = data.remote_sleep_supported ?
      '<section class="panel remote-sleep-panel" aria-labelledby="remote-sleep-title"><header class="power-section-head"><h2 id="remote-sleep-title">Remote sleep mode</h2></header>' +
      '<div class="power-block"><div class="power-parameter"><div><label class="power-setting-title" for="remote-poll">Polling interval</label><p class="power-description">Time between radio wake-up events.</p></div><div class="inline-field"><input id="remote-poll" name="remote_poll_interval_ms" type="number" min="25" max="1800" step="1" value="' + Number(data.remote_sleep_poll_interval_ms) + '" required><span>ms</span></div></div>' +
      '<div class="power-parameter"><div><label class="power-setting-title" for="remote-duty">Receive duty cycle</label><p class="power-description">Nominal maximum receive time per polling cycle.</p></div><select id="remote-duty" name="remote_rx_time">' + dutyOptions + '</select></div>' +
      '<div class="power-parameter"><div><label class="power-setting-title" for="remote-calibration">Radio calibration</label><p class="power-description">More frequent calibration improves consistency but uses more power.</p></div><select id="remote-calibration" name="remote_calibration"><option value="every_fourth"' + (data.remote_sleep_calibration === "every_fourth" ? ' selected' : '') + '>Every fourth wake</option><option value="every_wake"' + (data.remote_sleep_calibration === "every_wake" ? ' selected' : '') + '>Every wake</option></select></div>' +
      '<p class="power-note">Short transmissions can fall between polls. Hold the remote button until the controller wakes.</p></div>' +
      '<div class="power-block"><div class="toggle-setting">' + checkbox("two_stage_remote_sleep", "Use two-stage remote sleep", data.two_stage_remote_sleep_enabled) + '<p class="power-description">Starts with a longer-range profile, then changes to the long-term profile.</p></div>' +
      '<div id="two-stage-settings"><div class="power-parameter"><div><label class="power-setting-title" for="remote-duration">Initial-stage duration</label><p class="power-description">Time before switching to the long-term profile.</p></div><div class="inline-field"><input id="remote-duration" name="remote_initial_duration_s" type="number" min="60" max="2592000" step="1" value="' + Number(data.remote_sleep_initial_duration_s) + '" required><span>s</span></div></div>' +
      '<div class="power-parameter"><div><label class="power-setting-title" for="remote-evaluation">Wake qualification window</label><p class="power-description">Time allowed for a paired frame or physical input after waking.</p></div><div class="inline-field"><input id="remote-evaluation" name="remote_wake_evaluation_s" type="number" min="1" max="300" step="1" value="' + Number(data.remote_wake_evaluation_s) + '" required><span>s</span></div></div></div>' +
      '<div class="power-parameter"><div><label class="power-setting-title" for="initial-threshold">Initial carrier threshold</label><p class="power-description">Lower values provide longer wake range.</p></div><div class="inline-field"><input id="initial-threshold" name="remote_initial_threshold_dbm" type="number" min="-74" max="-54" step="1" value="' + Number(data.remote_sleep_initial_threshold_dbm) + '" required><span>dBm</span></div></div>' +
      '<div class="power-parameter"><div><label class="power-setting-title" for="long-threshold">Long-term carrier threshold</label><p class="power-description">Higher values reduce distant and unwanted wakes.</p></div><div class="inline-field"><input id="long-threshold" name="remote_long_threshold_dbm" type="number" min="-74" max="-54" step="1" value="' + Number(data.remote_sleep_long_threshold_dbm) + '" required><span>dBm</span></div></div></div>' +
      '</section>' : '';
    return '<form id="configuration-form" class="config-form power-config-form" data-action="power">' +
      '<section class="panel power-main-panel" aria-labelledby="controller-sleep-title"><header class="power-section-head"><h2 id="controller-sleep-title">Controller sleep mode</h2></header>' +
      '<div class="power-block"><strong class="power-setting-title" id="sleep-delay-label">Enter sleep after</strong><p class="power-description">Time of inactivity before the controller enters sleep mode.</p>' +
      '<div class="duration-grid" role="group" aria-labelledby="sleep-delay-label">' +
      '<label class="number-box"><span>Days</span><input name="sleep_days" type="number" min="0" step="1" value="' + days + '" required></label>' +
      '<label class="number-box"><span>Hours</span><input name="sleep_hours" type="number" min="0" step="1" value="' + hours + '" required></label>' +
      '<label class="number-box"><span>Seconds</span><input name="sleep_seconds" type="number" min="0" step="1" value="' + seconds + '" required></label></div>' +
      '<input name="idle_timeout_s" type="hidden" value="' + total + '"><div class="power-summary"><span>Total sleep delay</span><strong id="sleep-total"></strong></div><div class="power-summary power-countdown"><span>Idle time to shutdown</span><strong id="idle-countdown">Checking...</strong></div></div></section>' +
      remote + '<button class="button primary wide" type="submit">Save configuration</button>' +
      '<button class="button primary wide" id="reboot-open" type="button">Reboot</button></form>' +
      confirmationDialog("reboot-dialog", "Reboot controller?", "The controller will briefly shut down to reboot. Continue?", "Reboot");
  }

  function renderConfigurationPage(data) {
    if (page === "configuration-pop-up") return popUpConfiguration(data);
    if (page === "configuration-adjustments") return adjustmentsConfiguration(data);
    if (page === "configuration-inputs") return configurationForm("remote", remoteConfiguration(data));
    if (page === "configuration-safety") return safetyConfiguration(data);
    if (page === "configuration-power") return powerConfiguration(data);
    if (page === "configuration-calibration") return calibrationConfiguration(data);
    if (page === "configuration-wifi") return wifiConfiguration(data);
    return "";
  }

  function calibrationConfiguration(data) {
    var batteryIcon = '<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="3" y="7" width="17" height="10" rx="2"/><path d="M22 10v4M7 12h4m-2-2v4m5-2h3"/></svg>';
    var currentIcon = '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M13 2 4 14h7l-1 8 10-12h-8l1-8Z"/></svg>';
    var identityIcon = '<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="3" y="5" width="18" height="14" rx="2"/><path d="M7 9h4M7 13h7M17 9h.01"/></svg>';
    function fixed(value) { return Number(value || 0).toFixed(6); }
    function procedure(path, icon, title, description) {
      return '<a class="calibration-procedure" href="' + path + '"><span class="config-icon-tile">' + icon + '</span>' +
        '<span class="config-item-copy"><strong>' + title + '</strong><small>' + description + '</small></span>' +
        '<svg class="config-chevron" aria-hidden="true" viewBox="0 0 24 24"><path d="m9 6 6 6-6 6"/></svg></a>';
    }
    var manufacturingWifi = data.manufacturing_access ? '<section class="calibration-section" aria-labelledby="manufacturing-wifi-title">' +
      '<h2 id="manufacturing-wifi-title">Manufacturing Wi-Fi</h2><label class="toggle-row"><span><strong>Keep Wi-Fi active with light switch on</strong>' +
      '<small>Temporary for this boot only. Restarting or removing power always turns this override off.</small></span>' +
      '<input id="manufacturing-wifi-override" class="switch" type="checkbox"' + (data.manufacturing_wifi_override ? ' checked' : '') + '></label>' +
      '<p class="battery-cal-notice" id="manufacturing-wifi-notice" role="status" hidden></p></section>' : '';
    var procedures = data.manufacturing_access ? '<section class="calibration-section" aria-labelledby="calibration-procedures-title">' +
      '<h2 id="calibration-procedures-title">Calibration procedures</h2><nav class="calibration-procedures" aria-label="Calibration procedures">' +
      procedure("/calibration/battery-voltage", batteryIcon, "Battery voltage calibration", "Calibrate the battery voltage measurement") +
      procedure("/calibration/motor-current", currentIcon, "Motor current calibration", "Calibrate RH and LH motor current measurements") +
      procedure("/calibration/controller-identity", identityIcon, "Controller identity configuration", "Provision and lock controller production identity") +
      '</nav></section>' : '';
    var shipment = data.manufacturing_access ? '<section class="factory-reset-zone shipment-finalization" aria-labelledby="shipment-finalization-title"><h2 id="shipment-finalization-title">Shipment finalization</h2><div><span><strong>' +
      (data.shipment_mode ? 'Shipment mode active' : 'Finalize controller for shipment') + '</strong><small>Clear statistics, errors, diagnostics, customer configuration and learned timing while preserving manufacturing data, paired remote, electrical calibration and Wi-Fi credentials.</small></span>' +
      '<span class="dialog-actions shipment-card-actions"><button class="button danger" id="shipment-finalization-open" type="button"' + (data.shipment_mode ? ' hidden' : '') + '>Finalize for shipment</button>' +
      '<a class="button primary" id="shipment-label-open" href="/shipment-label" target="_blank" rel="noopener"' + (data.shipment_mode ? '' : ' hidden') + '>Prepare unit label</a></span></div></section>' +
      '<dialog id="shipment-finalization-dialog"><h2>Finalize for shipment?</h2><p>The controller will enter shipment mode until its shutdown</p><div class="dialog-actions"><button class="button ghost" data-shipment-cancel type="button">Cancel</button><button class="button danger" data-shipment-confirm type="button">Finalize for shipment</button></div></dialog>' +
      '<dialog id="shipment-finalization-failed"><h2>Shipment finalization failed</h2><p data-shipment-failure-message>The controller could not complete shipment cleanup.</p><div class="dialog-actions"><button class="button primary" data-shipment-failure-close type="button">OK</button></div></dialog>' +
      '<dialog id="shipment-finalization-complete"><h2>Shipment finalization complete</h2><p>Export requested. Verify the downloaded file. Prepare and verify the unit label before disconnecting power.</p><div class="dialog-actions shipment-complete-actions"><a class="button primary" href="/shipment-label" target="_blank" rel="noopener">Prepare unit label</a><button class="button ghost" data-shipment-close type="button">Close</button></div></dialog>' : '';
    return '<div class="calibration-page"><section class="calibration-voltage" aria-label="Battery voltage"><span class="config-icon-tile">' + batteryIcon +
      '</span><span class="calibration-voltage-label">Battery voltage</span><output>' + Number(data.battery_voltage_v || 0).toFixed(2) +
      '<small>V</small></output></section><section class="calibration-section" aria-labelledby="calibration-constants-title">' +
      '<h2 id="calibration-constants-title">Calibration constants</h2><div class="calibration-table-wrap"><table><thead><tr><th scope="col">Channel</th>' +
      '<th scope="col">A / Scale</th><th scope="col">B / Offset</th></tr></thead><tbody><tr><th scope="row">Battery voltage</th><td>' + fixed(data.battery_a) +
      '</td><td>' + fixed(data.battery_b) + '</td></tr><tr><th scope="row">RH pop-up</th><td>' + fixed(data.rh_current_scale) + '</td><td>' +
      fixed(data.rh_current_offset_a) + '</td></tr><tr><th scope="row">LH pop-up</th><td>' + fixed(data.lh_current_scale) + '</td><td>' +
      fixed(data.lh_current_offset_a) + '</td></tr></tbody></table></div></section>' +
      '<section class="calibration-section timing-section" aria-labelledby="timing-calibration-title"><h2 id="timing-calibration-title">Pop-up time-to-go-down calibration</h2><div class="timing-grid">' + popUpTimingTable("rh", "RH pop-up", data.rh_timing) + popUpTimingTable("lh", "LH pop-up", data.lh_timing) + '</div>' +
      '<figure class="timing-chart"><div class="chart-header"><strong>Time to go down vs. voltage</strong><span><i class="chart-dot rh"></i>RH pop-up <i class="chart-dot lh"></i>LH pop-up</span></div><svg id="timing-chart" viewBox="0 0 680 260" role="img" aria-label="Pop-up lowering time by battery voltage"></svg></figure>' +
      '<div class="timing-actions"><button class="button danger" id="timing-clear" type="button">Clear tables</button><button class="button timing-undo" id="timing-undo" type="button" disabled>Undo</button><button class="button primary" id="timing-save" type="button" disabled>Save to controller</button></div><p class="battery-cal-notice" id="timing-save-notice" role="status" hidden></p></section>' +
      '<dialog id="timing-clear-confirm"><h2>Clear timing calibration?</h2><p>Are you sure you want to clear the timing calibration tables? Sleepy eyes may appear to be out of sync until the tables fill up again.</p><div class="dialog-actions"><button class="button ghost" data-timing-clear-cancel type="button">Cancel</button><button class="button danger" data-timing-clear-confirm type="button">Clear tables</button></div></dialog>' + manufacturingWifi + procedures + shipment + '</div>';
  }

  function renderBatteryVoltageCalibration(data) {
    var batteryIcon = '<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="3" y="7" width="17" height="10" rx="2"/><path d="M22 10v4M7 12h4m-2-2v4m5-2h3"/></svg>';
    return '<div class="battery-cal-page"><section class="calibration-voltage" aria-label="Controller battery voltage"><span class="config-icon-tile">' + batteryIcon +
      '</span><span class="calibration-voltage-label">Controller voltage</span><output id="battery-cal-voltage">' + Number(data.voltage_v).toFixed(2) + '<small>V</small></output></section>' +
      '<section class="battery-cal-section" aria-labelledby="battery-measurements-title"><div class="battery-cal-heading"><h2 id="battery-measurements-title">Measurements</h2><small id="battery-cal-count">0 measurements</small></div>' +
      '<div class="battery-cal-table-wrap"><table><thead><tr><th scope="col">#</th><th scope="col">DMM (V)</th><th scope="col">Controller (V)</th><th scope="col">Difference (V)</th><th scope="col" aria-label="Remove measurement"></th></tr></thead><tbody id="battery-cal-measurements"></tbody></table></div>' +
      '<form id="battery-cal-add" class="battery-cal-add"><div><label class="battery-cal-label" for="battery-cal-reference">Measured voltage (DMM)</label><div class="battery-cal-number"><input id="battery-cal-reference" type="number" inputmode="decimal" min="0" step="any" placeholder="0.000" required><span>V</span></div></div>' +
      '<button id="battery-cal-capture" class="button" type="submit"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 5v14M5 12h14"/></svg>Add measurement</button></form>' +
      '<p class="battery-cal-note">Enter the DMM reading at a stable voltage, then capture the controller reading.</p><p id="battery-cal-capture-notice" class="battery-cal-notice" role="status" hidden></p></section>' +
      '<section class="battery-cal-section battery-cal-panel" aria-labelledby="battery-constants-title"><h2 id="battery-constants-title">Calibration constants</h2><div class="battery-cal-constants">' +
      '<div><label class="battery-cal-label" for="battery-cal-a">A · Scale</label><div class="battery-cal-number"><input id="battery-cal-a" type="number" inputmode="decimal" step="any" value="' + Number(data.battery_a).toFixed(6) + '" required></div></div>' +
      '<div><label class="battery-cal-label" for="battery-cal-b">B · Offset</label><div class="battery-cal-number"><input id="battery-cal-b" type="number" inputmode="decimal" step="any" value="' + Number(data.battery_b).toFixed(6) + '" required><span>V</span></div></div></div>' +
      '<p id="battery-cal-fit" class="battery-cal-note battery-cal-fit" role="status">Add measurements at two or more different voltages to calculate A and B.</p><p class="battery-cal-formula">Corrected voltage = A × uncorrected voltage + B</p></section>' +
      '<button class="button primary wide battery-cal-save" id="battery-cal-save" type="button">Save calibration</button><p class="battery-cal-notice" id="battery-cal-save-notice" role="status" hidden></p></div>';
  }

  function bindBatteryVoltageCalibration(initial) {
    var samples = [];
    var active = { a: Number(initial.battery_a), b: Number(initial.battery_b) };
    var latest = initial;
    var initialText = "Add measurements at two or more different voltages to calculate A and B.";
    function byId(id) { return document.getElementById(id); }
    function notice(id, message, error) { var element = byId(id); element.textContent = message; element.classList.toggle("error", !!error); element.hidden = !message; }
    function fit(message, type) { var element = byId("battery-cal-fit"); element.textContent = message; element.className = "battery-cal-note battery-cal-fit" + (type ? " " + type : ""); }
    function signed(value) { return (value > 0 ? "+" : "") + (Math.abs(value) < 0.0005 ? 0 : value).toFixed(3); }
    function updateVoltage(data) { latest = data; var output = byId("battery-cal-voltage"); if (output) output.firstChild.nodeValue = Number(data.voltage_v).toFixed(2); }
    function renderSamples() {
      var body = byId("battery-cal-measurements"); body.replaceChildren();
      byId("battery-cal-count").textContent = samples.length + " measurement" + (samples.length === 1 ? "" : "s");
      if (!samples.length) { var emptyRow = document.createElement("tr"), emptyCell = document.createElement("td"); emptyRow.className = "battery-cal-empty"; emptyCell.colSpan = 5; emptyCell.innerHTML = '<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 9h18M10 9v11"/></svg>No measurements yet'; emptyRow.appendChild(emptyCell); body.appendChild(emptyRow); return; }
      samples.forEach(function (sample, index) {
        var tr = document.createElement("tr");
        [index + 1, sample.reference.toFixed(3), sample.measured.toFixed(3), signed(sample.reference - sample.measured)].forEach(function (value, column) { var td = document.createElement("td"); td.textContent = value; if (column === 3) td.className = "battery-cal-difference"; tr.appendChild(td); });
        var action = document.createElement("td"), remove = document.createElement("button"); remove.type = "button"; remove.className = "battery-cal-remove"; remove.setAttribute("aria-label", "Remove measurement " + (index + 1)); remove.innerHTML = '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M4 7h16M9 7V4h6v3m3 0-1 13H7L6 7m4 4v5m4-5v5"/></svg>';
        remove.addEventListener("click", function () { samples.splice(index, 1); renderSamples(); recalculate(); notice("battery-cal-save-notice", ""); }); action.appendChild(remove); tr.appendChild(action); body.appendChild(tr);
      });
    }
    function recalculate() {
      if (samples.length < 2) { fit(initialText + " Existing values retained."); return; }
      var meanX = samples.reduce(function (sum, point) { return sum + point.raw; }, 0) / samples.length;
      var meanY = samples.reduce(function (sum, point) { return sum + point.reference; }, 0) / samples.length;
      var xx = 0, xy = 0;
      samples.forEach(function (point) { xx += Math.pow(point.raw - meanX, 2); xy += (point.raw - meanX) * (point.reference - meanY); });
      if (xx < 1e-12) { fit("Use different measurement voltages to calculate both constants. Existing values retained.", "warn"); return; }
      var a = xy / xx, b = meanY - a * meanX;
      if (!Number.isFinite(a) || a <= 0 || !Number.isFinite(b)) { fit("Unable to calculate a valid positive scale. Check the measurements. Existing values retained.", "warn"); return; }
      byId("battery-cal-a").value = a.toFixed(6); byId("battery-cal-b").value = b.toFixed(6);
      fit("Calculated from " + samples.length + " measurements. Values can also be edited manually.", "good");
    }
    byId("battery-cal-add").addEventListener("submit", function (event) {
      event.preventDefault(); var reference = byId("battery-cal-reference").valueAsNumber, button = byId("battery-cal-capture");
      if (!Number.isFinite(reference) || reference < 0) return; button.disabled = true; byId("battery-cal-reference").disabled = true; notice("battery-cal-capture-notice", "");
      request("/api/calibration/battery-voltage").then(function (data) { updateVoltage(data); samples.push({ reference: reference, raw: Number(data.raw_voltage_v), measured: Number(data.voltage_v) }); renderSamples(); recalculate(); byId("battery-cal-reference").value = ""; notice("battery-cal-save-notice", ""); })
        .catch(function () { notice("battery-cal-capture-notice", "Could not capture a controller reading. Try again.", true); })
        .then(function () { button.disabled = false; byId("battery-cal-reference").disabled = false; byId("battery-cal-reference").focus(); });
    });
    ["battery-cal-a", "battery-cal-b"].forEach(function (id) { byId(id).addEventListener("input", function () { fit("Manual values. Changing the measurement table will recalculate them when possible."); notice("battery-cal-save-notice", ""); }); });
    byId("battery-cal-save").addEventListener("click", function () {
      var a = byId("battery-cal-a").valueAsNumber, b = byId("battery-cal-b").valueAsNumber, button = byId("battery-cal-save");
      if (!Number.isFinite(a) || a <= 0 || !Number.isFinite(b)) { notice("battery-cal-save-notice", "Enter a positive, finite A and a finite B before saving.", true); return; }
      button.disabled = true; var body = new URLSearchParams(); body.set("action", "calibration"); body.set("battery_a", String(a)); body.set("battery_b", String(b));
      portalFetch("/api/configuration", { method: "POST", body: body, cache: "no-store" }).then(function (response) { if (!response.ok) throw new Error("HTTP " + response.status); active = { a: a, b: b }; notice("battery-cal-save-notice", "Calibration accepted. The controller is applying the new constants."); window.setTimeout(function () { request("/api/calibration/battery-voltage").then(function (data) { updateVoltage(data); notice("battery-cal-save-notice", "Calibration accepted. Check the reading."); }).catch(function () { notice("battery-cal-save-notice", "Reading unavailable.", true); }); }, 300); })
        .catch(function () { notice("battery-cal-save-notice", "Could not save calibration.", true); }).then(function () { button.disabled = false; });
    });
    renderSamples();
    window.setInterval(function () { request("/api/calibration/battery-voltage").then(updateVoltage).catch(function () {}); }, 3000);
  }

  function renderMotorCurrentCalibration() {
    function motorCard(side, label) {
      return '<section class="motor-cal-card" aria-labelledby="motor-cal-' + side + '-title"><h2 id="motor-cal-' + side + '-title">' + label + ' pop-up</h2>' +
        '<button class="button motor-cal-run" id="motor-cal-' + side + '-run" type="button" data-side="' + side + '">Run test</button>' +
        '<div class="motor-cal-progress" id="motor-cal-' + side + '-progress" hidden><span></span></div><p class="motor-cal-state" id="motor-cal-' + side + '-state">No test performed</p>' +
        '<label class="battery-cal-label" for="motor-cal-' + side + '-voltage">Measured voltage (DMM)</label><div class="battery-cal-number"><input id="motor-cal-' + side + '-voltage" type="number" inputmode="decimal" min="0" step="any" placeholder="0.000" disabled><span>V</span></div>' +
        '<dl class="motor-cal-readings"><div><dt>Controller current</dt><dd><output id="motor-cal-' + side + '-current">-</output> A</dd></div><div><dt>Expected current (V/R)</dt><dd><output id="motor-cal-' + side + '-expected">-</output> A</dd></div><div><dt>Difference</dt><dd><output id="motor-cal-' + side + '-difference">-</output> A</dd></div></dl>' +
        '<div class="motor-cal-constant"><label class="battery-cal-label" for="motor-cal-' + side + '-scale">Scale</label><div class="battery-cal-number"><input id="motor-cal-' + side + '-scale" type="text" placeholder="-" readonly></div></div></section>';
    }
    return '<div class="motor-cal-page"><section class="motor-cal-setup"><h2>Test configuration</h2><div class="motor-cal-setup-grid"><div><label class="battery-cal-label" for="motor-cal-resistance">Expected resistance</label><div class="battery-cal-number"><input id="motor-cal-resistance" type="number" inputmode="decimal" min="0" step="any" value="4" required><span>&Omega;</span></div></div>' +
      '<div><label class="battery-cal-label" for="motor-cal-duration">Test duration</label><div class="battery-cal-number"><input id="motor-cal-duration" type="number" inputmode="numeric" min="1" max="10000" step="1" value="3000" required><span>ms</span></div></div></div><p class="battery-cal-notice" id="motor-cal-setup-notice" hidden></p></section>' +
      '<section class="motor-cal-section" aria-labelledby="motor-cal-current-title"><h2 id="motor-cal-current-title">Current calibration</h2><div class="motor-cal-grid">' + motorCard("rh", "RH") + motorCard("lh", "LH") + '</div></section>' +
      '<button class="button primary wide" id="motor-cal-save" type="button" disabled>Save calibration</button><p class="battery-cal-notice" id="motor-cal-save-notice" hidden></p></div>';
  }

  function bindMotorCurrentCalibration() {
    var sides = ["rh", "lh"], captures = { rh: null, lh: null }, calculated = { rh: null, lh: null }, running = false, pollTimer = 0;
    function byId(id) { return document.getElementById(id); }
    function notice(id, message, error) { var el = byId(id); el.textContent = message; el.classList.toggle("error", !!error); el.hidden = !message; }
    function resistance() { var value = byId("motor-cal-resistance").valueAsNumber; return Number.isFinite(value) && value > 0 ? value : null; }
    function durationMs() { var value = byId("motor-cal-duration").valueAsNumber; return Number.isSafeInteger(value) && value > 0 && value <= 10000 ? value : null; }
    function state(side, message, kind) { var el = byId("motor-cal-" + side + "-state"); el.textContent = message; el.className = "motor-cal-state" + (kind ? " " + kind : ""); }
    function refresh() { sides.forEach(function (side) { byId("motor-cal-" + side + "-run").disabled = running; byId("motor-cal-" + side + "-voltage").disabled = running || !captures[side]; }); byId("motor-cal-resistance").disabled = running; byId("motor-cal-duration").disabled = running; byId("motor-cal-save").disabled = running || !sides.every(function (side) { return calculated[side] !== null; }); }
    function recalculate(side) { var capture = captures[side], voltage = byId("motor-cal-" + side + "-voltage").valueAsNumber, r = resistance(), expected = null, scale = null; if (capture && r !== null && Number.isFinite(voltage) && voltage > 0) { expected = voltage / r; var value = expected / capture.raw; if (Number.isFinite(value) && value > 0 && Number(value.toFixed(6)) > 0) scale = value; } calculated[side] = scale === null ? null : Number(scale.toFixed(6)); byId("motor-cal-" + side + "-current").textContent = capture ? capture.raw.toFixed(3) : "-"; byId("motor-cal-" + side + "-expected").textContent = expected === null ? "-" : expected.toFixed(3); var difference = expected !== null && capture ? expected - capture.raw : null; byId("motor-cal-" + side + "-difference").textContent = difference === null ? "-" : (difference > 0 ? "+" : "") + difference.toFixed(3); byId("motor-cal-" + side + "-scale").value = calculated[side] === null ? "" : calculated[side].toFixed(6); refresh(); }
    function invalidate(side, message) { captures[side] = null; calculated[side] = null; byId("motor-cal-" + side + "-voltage").value = ""; state(side, message || "No test performed"); recalculate(side); }
    function showFailure(side, data) {
      var message = "Test failed: " + (data.reason || "unknown");
      if (data.reason === "motor_driver_fault") {
        state(side, "Test blocked. Check both motor driver fault inputs in Diagnostics.", "warn");
        return;
      }
      if (data.reason === "motor_power_not_ready") {
        state(side, "Motor power isn't ready. Check the 12 V supply, wait a moment and retry.", "warn");
        return;
      }
      if (data.reason === "signal_too_small") {
        message = "Current change too small (" + Number(data.uncorrected_current_a).toFixed(3) + " A, " + data.sample_count + " samples). Check Diagnostics.";
      }
      state(side, message, "warn");
      request("/api/diagnostics").then(function (diagnostics) {
        if (byId("motor-cal-" + side + "-state").textContent !== message) return;
        var faults = [];
        sides.forEach(function (key) {
          var label = key.toUpperCase();
          if (diagnostics[key + "_motor_fault"]) faults.push(label + " motor fault");
          if (diagnostics[key + "_sense_fault"]) faults.push(label + " sense fault");
          if (diagnostics[key + "_motion_locked_out"]) faults.push(label + " motion locked");
        });
        if (faults.length) state(side, message + " " + faults.join(", ") + ".", "warn");
      }).catch(function () { /* Keep the calibration result if diagnostics are unavailable. */ });
    }
    function finish(side, data) { window.clearTimeout(pollTimer); running = false; byId("motor-cal-" + side + "-progress").hidden = true; if (data.status === "complete" && Number(data.uncorrected_current_a) > 0) { captures[side] = { raw: Number(data.uncorrected_current_a) }; state(side, "Test complete - enter DMM voltage", "good"); recalculate(side); byId("motor-cal-" + side + "-voltage").focus(); } else { showFailure(side, data); recalculate(side); } }
    function poll(side, revision) { request("/api/calibration/motor-current").then(function (data) { if ((data.status === "complete" || data.status === "failed") && Number(data.revision) > revision && data.motor === side) { finish(side, data); return; } pollTimer = window.setTimeout(function () { poll(side, revision); }, 250); }).catch(function () { running = false; byId("motor-cal-" + side + "-progress").hidden = true; state(side, "Connection lost. Check the controller before retrying.", "warn"); refresh(); }); }
    function run(side) { if (running) return; var r = resistance(), ms = durationMs(); if (r === null || ms === null) { notice("motor-cal-setup-notice", "Enter a positive resistance and a test duration from 1 to 10000 ms.", true); (r === null ? byId("motor-cal-resistance") : byId("motor-cal-duration")).focus(); return; } notice("motor-cal-setup-notice", ""); notice("motor-cal-save-notice", ""); request("/api/calibration/motor-current").then(function (before) { running = true; invalidate(side); refresh(); state(side, "Test running..."); var progress = byId("motor-cal-" + side + "-progress"), bar = progress.firstElementChild; progress.hidden = false; bar.style.transition = "none"; bar.style.width = "0%"; bar.offsetWidth; bar.style.transition = "width " + ms + "ms linear"; bar.style.width = "100%"; var body = new URLSearchParams(); body.set("motor", side); body.set("duration_ms", String(ms)); return portalFetch("/api/calibration/motor-current/test", { method: "POST", body: body, cache: "no-store" }).then(function (response) { if (!response.ok) throw new Error("HTTP " + response.status); poll(side, Number(before.revision)); }); }).catch(function () { running = false; byId("motor-cal-" + side + "-progress").hidden = true; state(side, "Could not start test.", "warn"); refresh(); }); }
    sides.forEach(function (side) { byId("motor-cal-" + side + "-run").addEventListener("click", function () { run(side); }); byId("motor-cal-" + side + "-voltage").addEventListener("input", function () { notice("motor-cal-save-notice", ""); recalculate(side); }); });
    byId("motor-cal-resistance").addEventListener("input", function () { notice("motor-cal-setup-notice", ""); notice("motor-cal-save-notice", ""); sides.forEach(function (side) { invalidate(side, captures[side] ? "Resistance changed - run test again" : "No test performed"); }); });
    byId("motor-cal-duration").addEventListener("input", function () { notice("motor-cal-setup-notice", ""); });
    byId("motor-cal-save").addEventListener("click", function () { if (running || !sides.every(function (side) { return calculated[side] !== null; })) return; var button = byId("motor-cal-save"), body = new URLSearchParams(); body.set("rh_scale", String(calculated.rh)); body.set("lh_scale", String(calculated.lh)); button.disabled = true; portalFetch("/api/calibration/motor-current/save", { method: "POST", body: body, cache: "no-store" }).then(function (response) { if (!response.ok) throw new Error("HTTP " + response.status); notice("motor-cal-save-notice", "Calibration accepted. The controller is saving both values."); window.setTimeout(function () { request("/api/calibration/motor-current").then(function (data) { if (Math.abs(Number(data.rh_scale) - calculated.rh) < 0.000001 && Math.abs(Number(data.lh_scale) - calculated.lh) < 0.000001) notice("motor-cal-save-notice", "Calibration values verified."); else notice("motor-cal-save-notice", "Could not verify the saved calibration.", true); }); }, 300); }).catch(function () { notice("motor-cal-save-notice", "Could not save calibration.", true); }).then(refresh); });
    refresh();
  }

  function localIsoDate() {
    var now = new Date();
    function two(value) { return String(value).padStart(2, "0"); }
    return now.getFullYear() + "-" + two(now.getMonth() + 1) + "-" + two(now.getDate());
  }

  function renderControllerIdentity(data) {
    var identityRows = '<div class="data-list">' + row("Manufacture date", data.manufacture_date) + row("Product serial", data.serial_number) +
      row("Board serial", data.board_serial) + row("Board revision", data.board_revision) + row("Intended car", data.car_model) + '</div>';
    var fixedRows = '<div class="data-list">' + row("Initial firmware", data.initial_firmware) + row("Compiled board", data.compiled_board) + row("Wi-Fi unique ID", data.unique_id) + '</div>';
    if (data.locked) return '<div class="battery-cal-page">' + panel("Controller identity", identityRows, "Provisioned and permanently locked") + panel("Controller details", fixedRows) + '</div>';
    return '<div class="battery-cal-page"><form id="identity-form" class="battery-cal-section battery-cal-panel">' +
      '<h2>Production identity</h2><div class="battery-cal-constants"><div><label class="battery-cal-label" for="identity-date">Manufacture date</label><div class="battery-cal-number"><input id="identity-date" name="manufacture_date" type="date" value="' + localIsoDate() + '" required></div></div>' +
      '<div><label class="battery-cal-label" for="identity-product-serial">Product serial</label><div class="battery-cal-number"><input id="identity-product-serial" name="serial_number" type="text" inputmode="numeric" pattern="[0-9]+" maxlength="12" autocomplete="off" required></div></div>' +
      '<div><label class="battery-cal-label" for="identity-board-serial">Board serial</label><div class="battery-cal-number"><input id="identity-board-serial" name="board_serial" type="text" pattern="[A-Za-z0-9_]+" maxlength="39" autocomplete="off" required></div></div>' +
      '<div><label class="battery-cal-label" for="identity-board-revision">Board revision</label><div class="battery-cal-number"><select id="identity-board-revision" name="board_revision">' +
      '<option>Revision E</option><option>Revision E HotFix 1</option><option>Revision E HotFix 2</option><option selected>Revision F</option></select></div></div>' +
      '<div><label class="battery-cal-label" for="identity-car">Intended car</label><div class="battery-cal-number"><select id="identity-car" name="car_model"><option selected>T18 Toyota Celica</option></select></div></div></div></form>' +
      '<section class="battery-cal-section"><h2>Controller details</h2>' + fixedRows + '</section>' +
      '<button class="button primary wide battery-cal-save" id="identity-save" type="button">Save identity</button><p class="battery-cal-notice" id="identity-notice" role="status" hidden></p>' +
      '<dialog id="identity-confirm"><h2>Save and lock controller identity?</h2><p>This identity can only be saved once. Verify every value before continuing.</p><div id="identity-confirm-values" class="data-list"></div><div class="dialog-actions"><button class="button ghost" data-identity-cancel type="button">Cancel</button><button class="button danger" data-identity-confirm type="button">Save and lock identity</button></div></dialog></div>';
  }

  function bindControllerIdentity() {
    var form = document.getElementById("identity-form");
    if (!form) return;
    var save = document.getElementById("identity-save"), dialog = document.getElementById("identity-confirm"), notice = document.getElementById("identity-notice");
    var product = document.getElementById("identity-product-serial"), board = document.getElementById("identity-board-serial");
    function showNotice(message, error) { notice.textContent = message; notice.classList.toggle("error", !!error); notice.hidden = !message; }
    function waitForLock(attempt) { return request("/api/calibration/controller-identity").then(function (data) { if (data.locked) return data; if (attempt >= 8) throw new Error("save not confirmed"); return new Promise(function (resolve) { window.setTimeout(resolve, 250); }).then(function () { return waitForLock(attempt + 1); }); }); }
    product.addEventListener("input", function () { product.value = product.value.replace(/[^0-9]/g, ""); showNotice(""); });
    board.addEventListener("input", function () { board.value = board.value.replace(/[^A-Za-z0-9_]/g, ""); showNotice(""); });
    save.addEventListener("click", function () {
      if (!form.reportValidity()) return;
      var values = new FormData(form);
      document.getElementById("identity-confirm-values").innerHTML = row("Manufacture date", values.get("manufacture_date")) + row("Product serial", values.get("serial_number")) + row("Board serial", values.get("board_serial")) + row("Board revision", values.get("board_revision")) + row("Intended car", values.get("car_model"));
      dialog.showModal();
    });
    dialog.querySelector("[data-identity-cancel]").addEventListener("click", function () { dialog.close(); });
    dialog.querySelector("[data-identity-confirm]").addEventListener("click", function () {
      var button = this, body = new URLSearchParams(new FormData(form));
      button.disabled = true; save.disabled = true; dialog.close(); showNotice("Submitting identity...");
      portalFetch("/api/calibration/controller-identity", { method: "POST", body: body, cache: "no-store" }).then(function (response) { if (!response.ok) throw new Error("HTTP " + response.status); return waitForLock(0); }).then(function (data) { content.innerHTML = renderControllerIdentity(data); }).catch(function () { showNotice("Could not save and verify the controller identity.", true); button.disabled = false; save.disabled = false; });
    });
  }

  function drawTimingChart() {
    var svg = document.getElementById("timing-chart");
    if (!svg) return;
    var ns = "http://www.w3.org/2000/svg";
    while (svg.firstChild) svg.removeChild(svg.firstChild);
    var tables = Array.prototype.slice.call(document.querySelectorAll(".timing-section table"));
    var series = tables.map(function (table, index) { return { cls: index ? "lh" : "rh", name: table.caption.textContent, points: Array.prototype.slice.call(table.querySelectorAll("tbody .timing-data-row:not(.timing-row-removed)")).map(function (row) { return { v: Number(row.getAttribute("data-timing-voltage")), ms: Number(row.getAttribute("data-timing-ms")) }; }).filter(function (point) { return isFinite(point.v) && isFinite(point.ms); }) }; });
    var all = [].concat.apply([], series.map(function (item) { return item.points; }));
    if (!all.length) { svg.setAttribute("hidden", ""); return; }
    svg.removeAttribute("hidden");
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

  function bindTimingCalibration() {
    var section = document.querySelector(".timing-section");
    var clearButton = document.getElementById("timing-clear");
    var undoButton = document.getElementById("timing-undo");
    var saveButton = document.getElementById("timing-save");
    var dialog = document.getElementById("timing-clear-confirm");
    var notice = document.getElementById("timing-save-notice");
    if (!section || !clearButton || !undoButton || !saveButton || !dialog || !notice) return;
    var deletions = { rh: [], lh: [] };
    var clearAll = false;
    function showNotice(message, error) { notice.textContent = message; notice.classList.toggle("error", !!error); notice.hidden = !message; }
    function markDirty() { saveButton.disabled = false; undoButton.disabled = false; showNotice(""); }
    section.addEventListener("click", function (event) {
      var button = event.target.closest(".timing-delete-row");
      if (!button) return;
      var side = button.getAttribute("data-timing-side");
      var decivolt = Number(button.getAttribute("data-timing-dv"));
      if (deletions[side].indexOf(decivolt) < 0) deletions[side].push(decivolt);
      button.closest("tr").classList.add("timing-row-removed");
      button.disabled = true;
      markDirty();
      drawTimingChart();
    });
    clearButton.addEventListener("click", function () { dialog.showModal(); });
    dialog.querySelector("[data-timing-clear-cancel]").addEventListener("click", function () { dialog.close(); });
    dialog.querySelector("[data-timing-clear-confirm]").addEventListener("click", function () {
      dialog.close();
      clearAll = true;
      section.querySelectorAll(".timing-delete-row").forEach(function (button) { button.closest("tr").classList.add("timing-row-removed"); button.disabled = true; });
      markDirty();
      drawTimingChart();
    });
    undoButton.addEventListener("click", function () {
      deletions = { rh: [], lh: [] };
      clearAll = false;
      section.querySelectorAll(".timing-row-removed").forEach(function (row) { row.classList.remove("timing-row-removed"); var button = row.querySelector(".timing-delete-row"); if (button) button.disabled = false; });
      undoButton.disabled = true;
      saveButton.disabled = true;
      showNotice("");
      drawTimingChart();
    });
    saveButton.addEventListener("click", function () {
      saveButton.disabled = true;
      clearButton.disabled = true;
      undoButton.disabled = true;
      var body = new URLSearchParams();
      body.set("clear_all", String(clearAll));
      body.set("rh_delete", deletions.rh.join(","));
      body.set("lh_delete", deletions.lh.join(","));
      portalFetch("/api/calibration/timing/save", { method: "POST", body: body, cache: "no-store" }).then(function (response) {
        if (!response.ok) throw new Error("HTTP " + response.status);
        showNotice("Timing calibration changes accepted. The controller is saving them.");
        window.setTimeout(function () { window.location.reload(); }, 500);
      }).catch(function () {
        showNotice("Could not save timing calibration changes.", true);
        saveButton.disabled = false;
        clearButton.disabled = false;
        undoButton.disabled = false;
      });
    });
  }

  function bindManufacturingWifiOverride() {
    var toggle = document.getElementById("manufacturing-wifi-override");
    var status = document.getElementById("manufacturing-wifi-notice");
    if (!toggle || !status) return;
    toggle.addEventListener("change", function () {
      var requested = toggle.checked;
      var body = new URLSearchParams();
      body.set("enabled", requested ? "true" : "false");
      toggle.disabled = true;
      status.hidden = true;
      portalFetch("/api/manufacturing/wifi-override", { method: "POST", body: body, cache: "no-store" }).then(function (response) {
        if (!response.ok) throw new Error("HTTP " + response.status);
        return response.json();
      }).then(function (data) {
        toggle.checked = !!data.enabled;
        status.textContent = data.enabled ? "Wi-Fi will remain active for this boot." : "Normal light-switch Wi-Fi behavior restored.";
        status.classList.remove("error");
        status.hidden = false;
      }).catch(function (error) {
        toggle.checked = !requested;
        status.textContent = "Could not update temporary Wi-Fi override: " + error.message;
        status.classList.add("error");
        status.hidden = false;
      }).then(function () { toggle.disabled = false; });
    });
  }

  function downloadControllerExport() {
    var link = document.createElement("a");
    link.href = "/api/export?generated_at=" + encodeURIComponent(new Date().toISOString());
    link.hidden = true;
    document.body.appendChild(link);
    link.click();
    link.remove();
  }

  function bindShipmentFinalization() {
    var open = document.getElementById("shipment-finalization-open");
    var confirmDialog = document.getElementById("shipment-finalization-dialog");
    var failureDialog = document.getElementById("shipment-finalization-failed");
    var completeDialog = document.getElementById("shipment-finalization-complete");
    var labelOpen = document.getElementById("shipment-label-open");
    if (!open || !confirmDialog || !failureDialog || !completeDialog) return;
    var failureMessage = failureDialog.querySelector("[data-shipment-failure-message]");
    function showFailure(message) {
      open.disabled = false;
      failureMessage.textContent = message || "The controller could not complete shipment cleanup.";
      failureDialog.showModal();
    }
    function poll() {
      request("/api/shipment-finalization").then(function (data) {
        if (data.status === "succeeded") {
          downloadControllerExport();
          open.disabled = true;
          open.hidden = true;
          if (labelOpen) labelOpen.hidden = false;
          completeDialog.showModal();
          return;
        }
        if (data.status === "failed") { showFailure(data.message); return; }
        window.setTimeout(poll, 250);
      }).catch(function (error) {
        showFailure("Could not read the finalization result: " + error.message);
      });
    }
    open.addEventListener("click", function () { confirmDialog.showModal(); });
    confirmDialog.querySelector("[data-shipment-cancel]").addEventListener("click", function () { confirmDialog.close(); });
    confirmDialog.querySelector("[data-shipment-confirm]").addEventListener("click", function () {
      confirmDialog.close();
      open.disabled = true;
      portalFetch("/api/shipment-finalization", { method: "POST", cache: "no-store" }).then(function (response) {
        if (!response.ok) throw new Error("HTTP " + response.status);
        poll();
      }).catch(function (error) {
        showFailure("Could not start shipment finalization: " + error.message);
      });
    });
    failureDialog.querySelector("[data-shipment-failure-close]").addEventListener("click", function () { failureDialog.close(); });
    completeDialog.querySelector("[data-shipment-close]").addEventListener("click", function () { completeDialog.close(); });
  }

  function enhanceNumberInputs(form) {
    Array.prototype.slice.call(form.querySelectorAll('input[type="number"]')).forEach(function (field) {
      if (field.getAttribute("data-stepper-ready") === "true") return;
      field.setAttribute("data-stepper-ready", "true");
      if (field.parentElement.classList.contains("field")) {
        var wrapper = document.createElement("span");
        wrapper.className = "number-control";
        field.parentElement.insertBefore(wrapper, field);
        wrapper.appendChild(field);
      }
      var controls = document.createElement("span");
      controls.className = "number-stepper";
      var owningLabel = field.closest("label");
      var label = owningLabel ? owningLabel.textContent.trim() : field.name;
      [1, -1].forEach(function (direction) {
        var button = document.createElement("button");
        button.type = "button";
        button.setAttribute("aria-label", (direction === 1 ? "Increase " : "Decrease ") + label);
        button.innerHTML = '<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="' +
          (direction === 1 ? "m4 10 4-4 4 4" : "m4 6 4 4 4-4") + '"/></svg>';
        button.addEventListener("click", function () {
          if (field.disabled) return;
          if (!Number.isFinite(field.valueAsNumber)) field.value = field.min || "0";
          else if (direction === 1) field.stepUp();
          else field.stepDown();
          field.dispatchEvent(new Event("input", { bubbles: true }));
          field.dispatchEvent(new Event("change", { bubbles: true }));
        });
        controls.appendChild(button);
      });
      field.after(controls);
    });
  }

  function bindConfigurationForm() {
    drawTimingChart();
    if (page === "configuration-calibration") { bindTimingCalibration(); bindManufacturingWifiOverride(); bindShipmentFinalization(); }
    var form = document.getElementById("configuration-form");
    if (!form) return;
    enhanceNumberInputs(form);
    var queueToggle = form.elements.wink_queue_enabled;
    var queueLimit = form.elements.max_queued_winks;
    if (queueToggle) {
      function syncQueue() {
        if (!queueToggle.checked && !queueLimit.validity.valid) queueLimit.value = queueLimit.defaultValue;
        queueLimit.disabled = !queueToggle.checked;
        queueLimit.parentElement.querySelectorAll("button").forEach(function (button) {
          button.disabled = queueLimit.disabled;
        });
      }
      queueToggle.addEventListener("change", syncQueue);
      syncQueue();
    }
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
    confirmToggle("wifi_enabled", "wifi-warning", false);

    if (page === "configuration-adjustments" || page === "configuration-pop-up") {
      var brightnessSlider = form.elements.brightness_percent;
      var brightnessOutput = document.getElementById("brightness-output");
      if (brightnessSlider && brightnessOutput) {
        var syncBrightness = function () { brightnessOutput.textContent = brightnessSlider.value + "%"; brightnessSlider.setAttribute("aria-valuetext", brightnessSlider.value + " percent"); paintSlider(brightnessSlider); };
        brightnessSlider.addEventListener("input", syncBrightness);
        syncBrightness();
      }
      ["rh_offset_ms", "lh_offset_ms"].forEach(function (name) {
        var slider = form.elements[name];
        var output = form.querySelector('[data-adjustment-output="' + name + '"]');
        if (!slider || !output || slider.type === "hidden") return;
        bindAlignment(slider, output);
      });
      var resetAlignment = document.getElementById("reset-alignment");
      var source = form.elements.source;
      if (source) {
        var controlled = brightnessSlider || form.elements.rh_offset_ms;
        var reading = brightnessOutput || form.querySelector('[data-adjustment-output="rh_offset_ms"]');
        var softwareValue = controlled.value;
        function displayPot(data) {
          if (!controlled.disabled) return;
          if (!Number.isFinite(data[controlled.name])) {
            reading.textContent = "Waiting for reading";
            controlled.setAttribute("aria-valuetext", reading.textContent);
            return;
          }
          controlled.value = data[controlled.name];
          controlled.dispatchEvent(new Event("input"));
        }
        function pollPot() {
          if (!controlled.disabled || pollingPot) return;
          pollingPot = true;
          request("/api/pots").then(displayPot).catch(function () { displayPot({}); }).then(function () {
            pollingPot = false;
            if (controlled.disabled) potTimer = window.setTimeout(pollPot, 500);
          });
        }
        var potTimer, pollingPot = false;
        function syncSource() {
          window.clearTimeout(potTimer);
          if (!controlled.disabled) softwareValue = controlled.value;
          controlled.disabled = source.value === "pot";
          if (resetAlignment) resetAlignment.lastChild.textContent = controlled.disabled ? "Center LH" : "Center both";
          if (controlled.disabled) {
            displayPot({});
            pollPot();
          } else {
            controlled.value = softwareValue;
            controlled.dispatchEvent(new Event("input"));
          }
        }
        source.addEventListener("change", syncSource);
        syncSource();
      }
      if (brightnessSlider) bindBrightnessPreview(brightnessSlider, source);
      if (resetAlignment) resetAlignment.addEventListener("click", function () {
        if (!form.elements.rh_offset_ms.disabled) form.elements.rh_offset_ms.value = "0";
        form.elements.lh_offset_ms.value = "0";
        if (!form.elements.rh_offset_ms.disabled) form.elements.rh_offset_ms.dispatchEvent(new Event("input"));
        form.elements.lh_offset_ms.dispatchEvent(new Event("input"));
      });
    }

    if (page === "configuration-safety") {
      confirmToggle("sleepy_headlights", "sleepy-safety-warning", true);
      confirmToggle("remote_headlights", "remote-safety-warning", true);
      confirmToggle("stall_enabled", "stall-disable-warning", false);
      var stallToggle = form.elements.stall_enabled;
      var stallFields = document.getElementById("stall-fields");
      var stallExpand = document.getElementById("stall-expand");
      var stallDialog = document.getElementById("stall-settings-warning");
      var setStallExpanded = function (expanded) {
        stallFields.hidden = !expanded;
        stallExpand.setAttribute("aria-expanded", String(expanded));
      };
      var syncStall = function () { stallFields.disabled = !stallToggle.checked || stallToggle.disabled; };
      stallToggle.addEventListener("change", syncStall);
      document.getElementById("stall-disable-warning").addEventListener("close", syncStall);
      stallExpand.addEventListener("click", function () {
        if (!stallFields.hidden) { setStallExpanded(false); return; }
        stallDialog.showModal();
      });
      stallDialog.querySelector("[data-stall-cancel]").addEventListener("click", function () { stallDialog.close(); });
      stallDialog.querySelector("[data-stall-confirm]").addEventListener("click", function () { stallDialog.close(); setStallExpanded(true); });
      form.addEventListener("invalid", function (event) { if (stallFields.contains(event.target)) setStallExpanded(true); }, true);
      syncStall();
    }

    if (page === "configuration-power") {
      var reboot = document.getElementById("reboot-open");
      var rebootDialog = document.getElementById("reboot-dialog");
      reboot.addEventListener("click", function () { rebootDialog.showModal(); });
      rebootDialog.querySelector("[data-dialog-cancel]").addEventListener("click", function () { rebootDialog.close(); });
      rebootDialog.querySelector("[data-dialog-confirm]").addEventListener("click", function () {
        reboot.disabled = true;
        rebootDialog.close();
        fetch("/api/reboot", { method: "POST", cache: "no-store" }).then(function (response) {
          if (response.status !== 202) throw new Error("Reboot request failed (HTTP " + response.status + ")");
          ending = reboot.textContent = "Restart expected";
          clearTimeout(retry);
          refresh();
        }).catch(function (error) { reboot.disabled = false; showError(error); });
      });
      var durationFields = ["sleep_days", "sleep_hours", "sleep_seconds"].map(function (name) { return form.elements[name]; });
      var timeoutField = form.elements.idle_timeout_s;
      var totalOutput = document.getElementById("sleep-total");
      var syncDuration = function () {
        var values = durationFields.map(function (field) { return field.valueAsNumber; });
        var total = values[0] * 86400 + values[1] * 3600 + values[2];
        var valid = durationFields.every(function (field) { return field.validity.valid; }) && Number.isSafeInteger(total) && total > 0 && total <= 4294967;
        timeoutField.value = valid ? String(total) : "";
        totalOutput.textContent = valid ? preciseDuration(total) : "-";
        timeoutField.setCustomValidity(valid ? "" : "Enter a smaller valid sleep delay.");
      };
      durationFields.forEach(function (field) { field.addEventListener("input", syncDuration); });
      syncDuration();
      var idleCountdown = document.getElementById("idle-countdown");
      var updateIdleCountdown = function () {
        if (ending) return;
        request("/api/status").then(function (status) {
          idleCountdown.textContent = preciseDuration(status.idle_remaining_s);
        }).catch(function () {
          idleCountdown.textContent = "Unavailable";
        }).then(function () { window.setTimeout(updateIdleCountdown, 1000); });
      };
      updateIdleCountdown();
      var twoStageToggle = form.elements.two_stage_remote_sleep;
      var twoStageSettings = document.getElementById("two-stage-settings");
      if (twoStageToggle && twoStageSettings) {
        var syncRemoteSettings = function () { twoStageSettings.hidden = !twoStageToggle.checked; };
        twoStageToggle.addEventListener("change", syncRemoteSettings);
        syncRemoteSettings();
      }
    }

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
    var button = form.querySelector("button[type=submit]");
    button.insertAdjacentHTML("beforebegin", '<div role="status" id="feedback"></div>');
    var feedback = document.getElementById("feedback");
    var saving = false, result = "", ending = "", link = "Connected";
    function values() {
      var body = new URLSearchParams(new FormData(form));
      form.querySelectorAll("input[type=number]:enabled").forEach(function (field) {
        if (body.has(field.name) && field.value) body.set(field.name, String(field.valueAsNumber));
      });
      // Disabled inputs are omitted from FormData. Keep the limit for re-enabling.
      if (queueLimit && queueLimit.disabled) body.set(queueLimit.name, String(queueLimit.valueAsNumber));
      // The controller consumes the total, not the three duration inputs.
      if (timeoutField && timeoutField.value) durationFields.forEach(function (field) { body.delete(field.name); });
      return body;
    }
    var baseline = values().toString();
    function refresh() {
      var dirty = baseline !== values().toString();
      button.disabled = saving || !dirty || !!ending || link !== "Connected";
      feedback.textContent = ending || link + " · " + (saving ? "Saving..." :
        (result || (dirty ? "Unsaved changes" : "No changes")));
    }
    connection = function (state) {
      if (ending || state === link) return;
      link = state;
      notice.hidden = state === "Connected";
      if (!notice.hidden) {
        notice.className = "notice";
        notice.textContent = state;
        var progress = document.getElementById("pair-progress");
        if (progress && progress.open) progress.close();
      }
      [reboot, document.getElementById("pair-remote"), document.querySelector("#reboot-dialog [data-dialog-confirm]"), document.querySelector("[data-pair-next]")].forEach(function (control) {
        if (control) control.inert = !notice.hidden;
      });
      refresh();
    };
    function reconnect() {
      if (ending) return;
      clearTimeout(retry);
      retry = null;
      connection("Reconnecting · readings stale");
      request("/api/status").catch(function () {});
    }
    window.addEventListener("offline", lost);
    window.addEventListener("online", reconnect);
    document.addEventListener("visibilitychange", function () {
      if (!document.hidden && !ending) reconnect();
    });
    window.addEventListener("beforeunload", function (event) {
      if (!ending && (saving || baseline !== values().toString())) {
        event.preventDefault();
        event.returnValue = true;
      }
    });
    function edited() { result = ""; refresh(); }
    form.addEventListener("input", edited);
    form.addEventListener("change", edited);
    document.addEventListener("close", refresh, true);
    refresh();
    form.addEventListener("submit", async function (event) {
      event.preventDefault();
      refresh();
      if (button.disabled || document.querySelector("dialog[open]")) return;
      var body = values(), submitted = body.toString();
      body.set("action", form.dataset.action);
      saving = true;
      refresh();
      try {
        var response = await fetch("/api/configuration", { method: "POST", body: body,
          cache: "no-store", signal: AbortSignal.timeout(10000) });
        if (response.status === 202 && (await response.json()).accepted === true) {
          if (queueLimit) queueLimit.defaultValue = body.get(queueLimit.name);
          baseline = submitted;
          result = "Accepted" + (baseline !== values().toString() ? " · newer edits unsaved" : "");
          if (wifiToggle && !body.has("wifi_enabled")) result += " · off after reboot";
        } else result = "Not accepted (" + response.status + "). Check settings and retry.";
      } catch (_) {
        result = "Result unknown. Check before retrying.";
        lost();
      } finally {
        saving = false;
        refresh();
      }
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
    var presses = null;
    if (pairButton) {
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
    }

    function flash(buttons) {
      window.clearTimeout(flashTimer);
      document.getElementById("remote-signal").classList.add("active");
      document.getElementById("remote-signal").setAttribute("aria-label", "Remote signal received");
      document.querySelectorAll("[data-remote-key]").forEach(function (key) { key.classList.toggle("active", buttons.indexOf(Number(key.getAttribute("data-remote-key"))) !== -1); });
      flashTimer = window.setTimeout(function () { document.getElementById("remote-signal").classList.remove("active"); document.getElementById("remote-signal").setAttribute("aria-label", "No remote signal"); document.querySelectorAll("[data-remote-key]").forEach(function (key) { key.classList.remove("active"); }); }, 600);
    }
    function poll() {
      request("/api/remote").then(function (status) {
        if (!pairButton) {
          document.getElementById("remote-state").textContent = status.connected ? "Receiver connected" : "Receiver unavailable";
          if (presses && status.connected) {
            var changed = [1, 2, 3, 4].filter(function (button) { return status.presses[button - 1] !== presses[button - 1]; });
            if (changed.length) flash(changed);
          }
          presses = status.presses;
          return;
        }
        pairButton.disabled = !status.connected || status.pairing_state === "waiting";
        document.getElementById("remote-state").textContent = status.connected ? (status.paired ? "Paired" : "No remote paired") : "Receiver unavailable";
        document.getElementById("remote-id").textContent = status.paired ? "0x" + Number(status.remote_id).toString(16).toUpperCase().padStart(5, "0") : "Not paired";
        if (sequence !== null && status.frame_sequence !== sequence) flash(status.last_frame_paired ? [status.last_button] : []);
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
    function check(label, state, detail, stateLabel) {
      var names = { good: "Healthy", warn: "Warning", bad: "Fault", neutral: "Not supported" };
      return '<div class="health-row ' + state + '"><span class="health-dot"></span><span class="health-copy"><strong>' + escapeHtml(label) +
        '</strong><small>' + escapeHtml(detail) + '</small></span><span class="health-state">' + escapeHtml(stateLabel || names[state]) + '</span></div>';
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
    function group(label, children, id) {
      return '<div class="health-group"' + (id ? ' id="' + id + '"' : '') + '><div class="health-group-title">' + escapeHtml(label) + '</div>' + children + '</div>';
    }
    var checks = "";
    checks += check("Controller loop", data.snapshot_age_ms <= 7000 ? "good" : "bad", data.snapshot_age_ms <= 7000 ? "Live data is updating" : "Live data is stale");
    checks += check("Battery input", data.battery_voltage_v > 0.05 ? "good" : "bad", Number(data.battery_voltage_v).toFixed(2) + " V" + (data.bench_mode ? " - bench mode" : ""));
    if (!data.hotspot_supported) checks += check("Hotspot temperature", "neutral", "Not fitted on this board");
    else checks += check("Hotspot temperature", data.hotspot_connected && data.hotspot_read_ok ? "good" : "bad", data.hotspot_connected && data.hotspot_read_ok ? data.hotspot_temperature : (data.hotspot_connected ? "Read failed" : "Sensor not connected"));
    if (data.ambient_supported) checks += check("Ambient temperature", data.ambient_connected && data.ambient_read_ok ? "good" : "bad", data.ambient_connected && data.ambient_read_ok ? data.ambient_temperature : (data.ambient_connected ? "Read failed" : "Sensor not connected"));
    checks += connected("Local I/O expander", data.local_expander_supported, data.local_expander_connected, "Responding");
    checks += connected("Fault I/O expander", data.fault_expander_supported, data.fault_expander_connected, "Responding");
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
    if (data.external_expander_supported && !data.remote_module_supported) {
      checks += check("Remote expander (PCF8574)", data.external_expander_connected ? "good" : "neutral", data.external_expander_connected ? "Responding" : "Not detected", data.external_expander_connected ? "Healthy" : "Optional");
    }
    if (data.remote_module_supported) {
      checks += group("Remote module", data.remote_module_installed ?
        connected("Remote-module I/O (PCA9536)", true, data.remote_module_io_connected, "Responding") +
          connected("Remote receiver (CC1101)", true, data.remote_module_radio_connected, "Responding") :
        check("Remote-module I/O (PCA9536)", "neutral", "Check skipped", "Not installed") +
          check("Remote receiver (CC1101)", "neutral", "Check skipped", "Not installed"), "remote-health");
    }
    var faulted = data.snapshot_age_ms > 7000 || data.battery_voltage_v <= 0.05 ||
      (data.hotspot_supported && (!data.hotspot_connected || !data.hotspot_read_ok)) ||
      (data.ambient_supported && (!data.ambient_connected || !data.ambient_read_ok)) ||
      (data.local_expander_supported && !data.local_expander_connected) ||
      (data.fault_expander_supported && !data.fault_expander_connected) ||
      (data.remote_module_supported && data.remote_module_installed && (!data.remote_module_io_connected || !data.remote_module_radio_connected)) ||
      data.rh_motor_fault || data.lh_motor_fault || data.rh_sense_fault || data.lh_sense_fault || data.illumination_fault ||
      data.rh_motion_locked_out || data.lh_motion_locked_out || data.new_error_since_boot;
    var warned = !faulted && data.error_count > 0;
    var summaryClass = faulted ? "bad" : (warned ? "warn" : "good");
    var summaryTitle = faulted ? "Board needs attention" : (warned ? "Board has warnings" : "Board is healthy");
    var summaryIcon = faulted ? "!" : (warned ? "!" : "\u2713");
    var summary = '<section class="health-summary ' + summaryClass + '"><span class="health-summary-icon">' + summaryIcon +
      '</span><span><strong>' + summaryTitle + '</strong><small>Current session ' + duration(data.session_runtime_s) + '</small></span></section>';
    var remoteSetting = data.remote_module_supported ? '<div class="remote-setting"><label for="remote-installed">Remote module installed</label>' +
      '<input class="switch" id="remote-installed" type="checkbox" role="switch" aria-controls="remote-health"' + (data.remote_module_installed ? ' checked' : '') + '></div>' : '';
    var identity = panel("Board information", '<div class="data-list">' + row("Board serial", data.board_serial || "Not recorded") +
      row("Current runtime", duration(data.session_runtime_s)) + row("Total runtime", duration(data.total_runtime_s)) +
      row("Board age", boardAge(data.manufacture_date)) + '</div>' + remoteSetting);
    var recorder = '<section class="panel"><a class="nav-card diagnostics" href="/diagnostic-recorder">' +
      '<span class="nav-icon" aria-hidden="true"><svg width="20" height="20" viewBox="0 0 20 20"><circle cx="10" cy="10" r="5" fill="currentColor"/></svg></span><span><strong>Diagnostic Recorder</strong>' +
      '<small>Record 30 seconds of inputs and motor activity</small></span><b aria-hidden="true">&rsaquo;</b></a></section>';
    return summary + recorder + identity + panel("Health checks", '<div class="health-list">' + checks + '</div>', "Updated every 3 seconds") + renderDataExport();
  }

  function bindDiagnostics() {
    var toggle = document.getElementById("remote-installed");
    if (!toggle) return;
    toggle.addEventListener("change", function () {
      var requested = toggle.checked;
      toggle.disabled = true;
      var body = new URLSearchParams();
      body.set("installed", String(requested));
      fetch("/api/diagnostics/remote-module-installed", { method: "POST", body: body, cache: "no-store" }).then(function (response) {
        if (!response.ok) throw new Error("HTTP " + response.status);
        window.setTimeout(loadPage, 250);
      }).catch(function (error) {
        toggle.checked = !requested;
        toggle.disabled = false;
        notice.hidden = false;
        notice.className = "notice";
        notice.textContent = "Could not save remote-module setting: " + error.message;
      });
    });
  }

  function recorderEventRow(fields) {
    var kind = fields[2], source = fields[3], before = fields[4], after = fields[5];
    var tone = {INPUT:"info", PRESS:"info", MOTOR:"accent", REQUEST:"accent", FAULT:"warn", ERROR:"bad"}[kind] || "";
    function readable(value) {
      return escapeHtml(value.split("_").map(function (word) {
        return /^(RH|LH)$/.test(word) ? word : word.charAt(0) + word.slice(1).toLowerCase();
      }).join(" "));
    }
    if (kind === "FAULT") source = source.replace(/_FAULT$/, "");
    var arrow = /^[01]$/.test(before) ? "&nbsp;\u2192&nbsp;" : "&nbsp;\u2192 ";
    var value = (before ? readable(before) + arrow : "") + readable(after);
    return '<div class="data-row"><span>' + escapeHtml(fields[1]) + '&nbsp;ms ' +
      badge(tone, readable(kind)) + ' ' + readable(source) +
      '</span><output>' + value + '</output></div>';
  }

  function recorderPage() {
    var api = "/api/diagnostic-recorder/", timer, revision = 0, previous = "";
    content.innerHTML = panel("Recording",
      '<p>A precise log of events will be captured. Try to reproduce the issue within 30 seconds. Wi-Fi will remain on regardless of light-switch position and for 60 seconds after the test ends. Return the light-switch to OFF position to maintain the Wi-Fi longer after the test ends.</p>' +
      '<p>Share the csv log with me at <a href="mailto:sheep.celica@gmail.com">sheep.celica@gmail.com</a></p>' +
      '<div id="rec-summary" class="data-list"></div>' + alertMessage("rec-warning", "") +
      actions('<button id="rec-action" class="button primary" disabled>Connecting...</button>' +
      '<button class="button primary" id="rec-download" type="button" hidden>Download CSV</button>'),
      "One recording is held in memory until replaced, cleared or power is lost.") +
      '<div id="rec-list"></div>';
    var action = document.getElementById("rec-action"), list = document.getElementById("rec-list");
    document.getElementById("rec-download").onclick = function () { window.location.href = api + "download"; };
    function fail(error) {
      notice.hidden = false;
      notice.textContent = "Recorder unavailable. " + error.message;
      timer = setTimeout(refresh, 2000);
    }
    function events(id) {
      list.innerHTML = panel("Recorded events", "Loading...");
      fetch(api + "events", {cache:"no-store"}).then(function (r) {
        if (!r.ok) throw new Error("Recording unavailable");
        return r.text();
      }).then(function (csv) {
        if (previous !== id) return;
        var rows = csv.trim().split(/\r?\n/).slice(1).map(function (line) { return line.split(","); });
        var changes = rows.filter(function (f) { return !/^(INITIAL_|FINAL_)/.test(f[2]); });
        list.innerHTML = panel("Recorded events",
          '<div class="section-title"><button type="button" class="button ghost" ' +
          'id="rec-snapshots" aria-controls="rec-events" aria-pressed="false">Show snapshots</button></div><div id="rec-events"></div>');
        var toggle = document.getElementById("rec-snapshots");
        function display(all) {
          var visible = all ? rows : changes;
          document.getElementById("rec-events").innerHTML = visible.length ?
            '<div class="data-list">' + visible.map(recorderEventRow).join("") + '</div>' :
            emptyState("No changes recorded.");
          toggle.textContent = all ? "Hide snapshots" : "Show snapshots";
          toggle.setAttribute("aria-pressed", String(all));
        }
        toggle.onclick = function () { display(toggle.getAttribute("aria-pressed") !== "true"); };
        display(false);
      }).catch(function () { list.textContent = "Could not load events. Reload to retry."; });
    }
    function refresh() {
      var current = revision;
      request(api + "status").then(function (s) {
        if (revision !== current) return;
        notice.hidden = true;
        var state = s.active ? "Recording" : s.complete ? (s.stopped ? "Stopped early" : "Complete") : "Ready";
        var summary = row("Status", state);
        if (s.active || s.complete) {
          summary += row(s.active ? "Remaining" : "Duration", ((s.active ? s.limit - s.elapsed : s.elapsed)/1000).toFixed(2) + " s") +
            row("Events including snapshots", s.count) + row("Input changes and presses", s.inputs) + row("Motor changes", s.motors);
        }
        if (s.active) summary += progressBar("Recording progress", s.limit, s.elapsed);
        if (s.grace) summary += row("Normal Wi-Fi rules resume in", Math.ceil(s.grace/1000) + " s");
        document.getElementById("rec-summary").innerHTML = summary;
        var warning = document.getElementById("rec-warning");
        warning.hidden = !s.dropped;
        warning.textContent = "Buffer full. " + s.dropped + " events dropped. Recording incomplete.";
        document.getElementById("rec-download").hidden = !s.complete;
        action.disabled = false;
        action.className = s.complete ? "button ghost" : "button primary";
        action.textContent = s.active ? "Stop recording" : s.complete ? "Record again" : "Start recording";
        action.onclick = function () {
          if (s.complete && !confirm("Replace the previous recording?")) return;
          ++revision;
          clearTimeout(timer);
          action.disabled = true;
          fetch(api + (s.active ? "stop" : "start"), {method:"POST"}).then(function (r) {
            if (!r.ok) throw new Error("Cannot change recording right now.");
            timer = setTimeout(refresh, 200);
          }).catch(fail);
        };
        var key = s.complete ? String(s.id) : "";
        if (key !== previous) {
          previous = key;
          if (s.complete) events(key);
          else list.innerHTML = "";
        }
        timer = setTimeout(refresh, s.active ? 500 : 2000);
      }).catch(function (error) { if (revision === current) fail(error); });
    }
    refresh();
  }

  function loadPage() {
    if (page === "home") return;
    var title = titles[page] || "Controller";
    var parent = page.indexOf("calibration-") === 0 ? "configuration-calibration" :
      page.indexOf("configuration-") === 0 ? "configuration" : null;
    if (parent) {
      document.querySelector(".breadcrumb a").href = "/" + parent;
      document.getElementById("parent-title").textContent = titles[parent];
    }
    document.querySelector(".breadcrumb [aria-current]").textContent = title;
    document.getElementById("page-title").textContent = title;
    if (page === "diagnostic-recorder") { recorderPage(); return; }
    if (page === "configuration") {
      var heading = document.querySelector(".subheader .title-row");
      if (heading) {
        heading.className = "config-heading";
        heading.insertAdjacentHTML("afterbegin", '<span aria-hidden="true">&#9881;&#xfe0e;</span>');
      }
      if (testing) return checkAccess();
      content.innerHTML = renderConfiguration();
      bindFactoryReset();
      checkAccess();
      return;
    }
    if (page === "calibration-battery-voltage") {
      request("/api/calibration/battery-voltage").then(function (data) { content.innerHTML = renderBatteryVoltageCalibration(data); bindBatteryVoltageCalibration(data); }).catch(showError);
      return;
    }
    if (page === "calibration-motor-current") {
      content.innerHTML = renderMotorCurrentCalibration(); bindMotorCurrentCalibration();
      return;
    }
    if (page === "calibration-controller-identity") {
      request("/api/calibration/controller-identity").then(function (data) { content.innerHTML = renderControllerIdentity(data); bindControllerIdentity(); }).catch(showError);
      return;
    }
    if (page.indexOf("configuration-") === 0) {
      request("/api/configuration").then(function (data) { content.innerHTML = renderConfigurationPage(data); bindConfigurationForm();
        if (location.hash) document.getElementById(location.hash.slice(1))?.scrollIntoView();
      }).catch(showError);
      return;
    }
    var paths = { statistics: "/api/statistics", manufacturing: "/api/manufacturing", errors: "/api/errors", diagnostics: "/api/diagnostics", firmware: "/api/status" };
    request(paths[page]).then(function (data) {
      if (notice) notice.hidden = true;
      if (page === "statistics") content.innerHTML = renderStatistics(data);
      if (page === "manufacturing") { content.innerHTML = renderManufacturing(data); bindDataExport(); }
      if (page === "errors") { content.innerHTML = renderErrors(data); bindErrorActions(); }
      if (page === "diagnostics") { content.innerHTML = renderDiagnostics(data); bindDiagnostics(); bindDataExport(); }
      if (page === "firmware") content.innerHTML = panel("Current firmware", '<div class="data-list">' + row("Version", data.firmware) + '<div class="data-row"><span>Build</span><output class="no-wrap">' + escapeHtml(data.build_timestamp) + '</output></div>' + row("Target board", data.board_id) + '</div>') + panel("Upload firmware", '<div class="empty">Web upload is not enabled yet.</div>');
    }).catch(showError);
  }

  loadPage();
  if (page === "diagnostics") setInterval(loadPage, 3000);
}());