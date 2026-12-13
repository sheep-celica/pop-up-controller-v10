#include "services/wifi/portal_assets.h"

namespace portal_assets
{
const char CONFIG_TIMING_CSS[] = R"CSS(
.timing-table-wrap th:last-child,.timing-table-wrap td:last-child{width:34px;padding-left:4px;padding-right:4px;text-align:center}
.timing-delete-row{display:flex;align-items:center;justify-content:center;width:25px;height:25px;margin:auto;padding:0 0 2px;border:1px solid #d6535b;border-radius:6px;background:#8f3036;color:#fff;font-family:Arial,sans-serif;font-size:17px;font-weight:700;line-height:1}
.timing-delete-row:hover{border-color:#ef7278;background:#b43d45}
.timing-delete-row:disabled{border-color:#704247;background:#48272a;color:#9d7b7e;cursor:default}
.timing-row-removed{opacity:.38;background:#17181b}
.timing-row-removed td:not(:last-child){text-decoration:line-through}
.timing-actions{display:flex;justify-content:flex-end;gap:10px;margin-top:14px}
.timing-actions .button{min-width:145px}
.timing-actions .button:disabled{opacity:.45}
.button.timing-undo{border-color:#4c91d9;background:#2869a8;color:#fff}
.button.timing-undo:hover{border-color:#70b2f3;background:#347fc5}
.timing-section .battery-cal-notice{margin-top:10px}
@media(max-width:520px){.timing-actions{flex-direction:column-reverse}.timing-actions .button{width:100%}}
)CSS";
}
