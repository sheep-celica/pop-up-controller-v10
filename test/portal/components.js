  document.title = "Component examples";
  document.getElementById("page-title").textContent = document.title;
  document.querySelector("[aria-current]").textContent = "Components";
  var feedback = location.hash === "#feedback" || location.hash === "#dialog";
  content.innerHTML = '<div id="examples">' + (feedback ?
    panel("Controller status", '<div class="data-list">' +
      row("Identifier", "PREVIEW-0123456789-ABCDEFGHIJKLMNOPQRSTUVWXYZ") +
      row("Duration", "1,200 ms") + '</div>' +
      actions(badge("good", "Ready") + badge("warn", "Pending") + badge("bad", "Failed"))) +
    panel("Recording", progressBar("Recording progress", 30, 12) +
      actions('<button class="button primary" disabled aria-busy="true">Recording...</button>' +
      '<button class="button danger" id="discard">Discard</button>')) +
    panel("Events", emptyState("No changes recorded.")) +
    confirmationDialog("discard-dialog", "Discard recording?", "This removes the example recording.", "Discard")
    : '<div class="popup-config-form">' +
    panel("Settings", checkbox("enabled", "Enable recording", true) +
      checkbox("repeat", "Repeat after the current recording finishes", false) +
      checkbox("locked", "Locked during recording", false)) +
    panel("Adjustment", alignmentSlider("position", "Position", 0) + remoteActionSelect(0, 1)) +
    '<section class="advanced-panel">' + disclosure("more", "options", "Advanced") +
    '<div id="options" hidden>' + checkbox("extra", "Record details", false) + '</div></section>' +
    panel("Timing", '<div class="advanced-body">' +
      input("delay", "Delay", 15, "number", 20, 100, 1, "Range 20 to 100", "ms") + '</div>' +
      alertMessage("range-error", "Enter 20 to 100 ms.") +
      '<button class="button primary wide" type="button">Apply</button>') + '</div>') + '</div>';
  if (feedback) {
    var dialog = document.getElementById("discard-dialog");
    document.getElementById("discard").onclick = function () { dialog.showModal(); };
    dialog.querySelectorAll("button").forEach(function (b) { b.onclick = function () { dialog.close(); }; });
  } else {
    content.querySelector("[name=locked]").disabled = true;
    bindAlignment(document.getElementById("position"), content.querySelector("[data-adjustment-output]"));
    var delay = content.querySelector("[name=delay]");
    delay.setAttribute("aria-describedby", "range-error");
    delay.oninput = function () {
      delay.setAttribute("aria-invalid", String(!delay.validity.valid));
      document.getElementById("range-error").hidden = delay.validity.valid;
    };
    delay.oninput();
    document.getElementById("more").onclick = function () {
      var options = document.getElementById("options");
      options.hidden = !options.hidden;
      this.setAttribute("aria-expanded", String(!options.hidden));
    };
  }
