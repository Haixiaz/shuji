#pragma once
// Cleanroom Thin Bridge Wiring Orbital Ledger SyncBus into shuji-studio (<= 25L, UTF-8 LF)
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include <windows.h>
#include <string>

namespace shuji::studio_host {

struct StudioApp;

void init_studio_mandate_state(StudioApp& app, const std::string& db_override = "");
void start_studio_mandate_runtime(StudioApp& app);
void stop_studio_mandate_runtime(StudioApp& app);
bool handle_studio_mandate_msg(StudioApp* app, HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& out_lr);

} // namespace shuji::studio_host
#endif
