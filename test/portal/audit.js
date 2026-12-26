async () => {
  const errors = [], warnings = [];
  const ids = new Set();
  for (const element of document.querySelectorAll("[id]")) {
    if (ids.has(element.id)) errors.push("Duplicate ID " + element.id);
    ids.add(element.id);
  }
  const root = document.querySelector("dialog[open]") || document.body;
  const doc = document.documentElement;
  const scrollYBefore = window.scrollY;
  const focusBefore = document.activeElement;
  const describe = e => (e.id ? "#" + e.id : e.localName + (e.name ? "[name=" + e.name + "]" :
    Array.from(e.classList).map(c => "." + c).join(""))) + " " + e.offsetWidth + "×" + e.offsetHeight;
  if (doc.scrollWidth > doc.clientWidth + 1)
    errors.push("Page overflow " + doc.scrollWidth + " > " + doc.clientWidth);
  const label = root.querySelector("img#preview[alt='Synthetic label']");
  if ((!root.innerText.trim() && !label?.naturalWidth) || /Loading(?:\u2026|\.\.\.)|Connecting\.\.\.|Checking\.\.\.|NaN|undefined/.test(root.innerText))
    errors.push("Blank or unresolved content");
  const controls = "a[href],button,input,select,textarea,summary,[role=button]";
  for (const e of root.querySelectorAll("*")) {
    if (!e.offsetWidth || !e.offsetHeight || getComputedStyle(e).visibility === "hidden") continue;
    const style = getComputedStyle(e);
    const box = e.getBoundingClientRect();
    const label = e.labels?.[0];
    const target = label && label.offsetWidth * label.offsetHeight > e.offsetWidth * e.offsetHeight ? label : e;
    if (box.right > doc.clientWidth + 1 && !e.closest(".timing-table-wrap"))
      errors.push("Outside viewport " + describe(e) + " right=" + Math.round(box.right));
    if (!e.matches("input,textarea,select") && e.clientWidth &&
       ((/hidden|clip/.test(style.overflowX) && e.scrollWidth > e.clientWidth + 2) ||
        (/hidden|clip/.test(style.overflowY) && e.scrollHeight > e.clientHeight + 2)))
      errors.push("Clipped " + describe(e) + " content " + e.scrollWidth + "×" + e.scrollHeight);
    if (e.matches("strong,b") && e.nextSibling?.matches?.("small") &&
        style.display === "inline" && getComputedStyle(e.nextSibling).display === "inline")
      warnings.push("Check adjacent label and help text " + describe(e.parentElement));
    if (!e.matches(controls)) continue;
    const name = e.getAttribute("aria-label") || e.getAttribute("aria-labelledby")?.split(" ")
      .map(id => document.getElementById(id)?.textContent).join("") || label?.textContent ||
      (e.matches("button,a,summary") && e.textContent) || e.title;
    if (!name?.trim()) errors.push("Unnamed " + describe(e));
    if (e.matches(":disabled")) continue;
    if (target.offsetWidth < 44 || target.offsetHeight < 44)
      warnings.push("Small target " + describe(target) + " for " + describe(e));
    e.scrollIntoView({block:"center", behavior:"instant"});
    const r = e.getBoundingClientRect();
    const hit = document.elementFromPoint(r.x+r.width/2, r.y+r.height/2);
    if (!e.contains(hit) && !label?.contains(hit) && hit?.closest("label")?.control !== e)
      errors.push("Obscured " + describe(e) + " by " + (hit ? describe(hit) : "viewport edge"));
    e.focus({preventScroll:true});
    if (document.activeElement !== e || e.tabIndex < 0) errors.push("Keyboard focus " + describe(e));
  }
  document.activeElement?.blur();
  if (focusBefore !== document.body) focusBefore?.focus({preventScroll:true});
  window.scrollTo({top:scrollYBefore,behavior:"instant"});
  return {errors:[...new Set(errors)], warnings:[...new Set(warnings)]};
}
