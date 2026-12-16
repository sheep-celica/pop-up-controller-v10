#pragma once

#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
void setup_wifi_bench_diagnostics();
bool wifi_bench_start_blocked();
void log_wifi_bench_status();
void resume_bench_wifi();
void return_to_matching_app0();
#endif
