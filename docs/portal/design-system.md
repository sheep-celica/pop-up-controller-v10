# Portal design system

Start the [offline preview](visual-testing.md) with `python scripts/portal_preview.py --case components@default`. The preview injects [examples](../../test/portal/components.js) into the production renderer closure at its startup call. Only the preview serves `/dev/components` and `/dev/examples.js`. Choose `#feedback` for status and actions. Open Discard to inspect a confirmation. These examples make no controller requests.

## Choosing a pattern

| Task | Reference | Owner and behavior |
|---|---|---|
| Navigation | [Home](../../web/index.html) and [subpage](../../web/page.html) | Use prominent `.nav-card` links on Home and a quiet breadcrumb on subpages. Configuration uses a compact grouped list. |
| Settings | Gallery default, Pop-up and Safety | Use `checkbox` for a labelled toggle row, `input` for limits and units, `alignmentSlider` with `bindAlignment` for offsets and `remoteActionSelect` for assignments. Keep a setting on one row where it fits. Stack wide controls below copy on phones. |
| Advanced settings | Pop-up and Safety | Start `disclosure` closed. Keep its target ID unique, update aria-expanded and preserve the existing warning and confirmation handlers. Place risk text beside the control. |
| Read-only data | Controller information and gallery feedback | Group `row` values in a data list. Use `panel` once per meaningful group. Wrap long values anywhere and align them right. Use tabular figures and keep units next to numeric values. |
| Procedures | Battery voltage and recorder | Place instructions before controls and results nearby. Use `badge` with text, `progressBar` with a name, `alertMessage` for feedback, `emptyState` for empty results and `actions` for related controls. |
| Confirmation | Gallery dialog and Power reboot | Use `confirmationDialog`, showModal and a specific verb. Put Cancel first. Keep typed reset, shipping and other specialized confirmations in their owning flow. |

[app.js](../../web/js/app.js) owns markup and binding. Pass trusted markup only to composition helpers. Use fixed IDs, class names and labels. Escape dynamic text once with escapeHtml before inserting it in markup, including preformatted badge content. Prefer textContent for updates. Preserve native types, names, constraints, labels and form submission. Use real disabled controls, retain a readable state label and pair color with text or an icon.

## Shared styles

[app.css](../../web/css/app.css) owns the centered 760 px shell, navigation, panels, fields, toggle labels, badges, base and primary buttons. [page.css](../../web/css/page.css) owns the common checkbox switch, number controls, sliders and danger buttons. [config.css](../../web/css/config.css) owns ghost buttons and dialogs. [Error cards](../../web/css/page-errors.css) retain their severity edge and metadata grid. Calibration tables, charts and the standalone update flow keep their specialized layouts. Avoid nested decorative cards, inline fixes and competing selectors.

- Use 4, 8, 12, 16, 20, 24 and 32 px spacing. Use 9 px control, 11 px inner and 14 px card radii. Aim for 28–36 px titles, 18 px section headings, 15–16 px labels, 16 px inputs, 13–14 px descriptions and at least 12 px metadata.
- Use background #0D0E10, surface #17181B, raised #1E2024, border #2B2D32, text #F4F4F5 and muted #96999F. Text on surface measures 16.15:1 and muted on raised 5.71:1 using sRGB relative luminance. Text on primary #B3343B measures 5.50:1. Accent #E5484D gives just 3.56:1 with that text, so reserve it for indicators. White on danger button #742B32 measures 9.84:1.
- Use --good for success, --warn for caution and --danger for error emphasis. Use --focus for a visible 2 px ring with room around it. Respect reduced motion and --disabled opacity. Aim for 44 px hit areas around compact switches. Keep linked labels clickable. Check Space, Enter, arrows, Escape and touch.
- Use local 24-unit SVGs with currentColor, rounded strokes and decorative icons hidden from assistive technology. Give icon-only buttons accessible names.

Legacy compact breadcrumbs, steppers, timing delete buttons, reset and reveal actions, some labels and mobile chart text still need individual review. Keep page-specific CSS changes subject to approval.
