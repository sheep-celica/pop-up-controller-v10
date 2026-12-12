#include "services/wifi/portal_assets.h"

namespace portal_assets
{
const char CONFIG_TIMING_CSS[] = R"CSS(
.timing-table-wrap th:last-child,.timing-table-wrap td:last-child{width:34px;padding-left:4px;padding-right:4px;text-align:center}
.timing-delete-row{display:grid;place-items:center;width:25px;height:25px;margin:auto;padding:0;border:1px solid #4a4d54;border-radius:6px;background:#24262b;color:#c7c9ce;font-size:1.05rem;line-height:1}
.timing-delete-row:hover{border-color:#c14a52;background:#542529;color:#fff}
.timing-actions{display:flex;justify-content:flex-end;gap:10px;margin-top:14px}
.timing-actions .button{min-width:145px}
.timing-actions .button:disabled{opacity:.45}
.timing-section .battery-cal-notice{margin-top:10px}
@media(max-width:520px){.timing-actions{flex-direction:column-reverse}.timing-actions .button{width:100%}}
)CSS";
}
