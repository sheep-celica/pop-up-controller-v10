#pragma once

#ifdef BOARD_CONFIG_HEADER
#include BOARD_CONFIG_HEADER
#elif defined(POPUP_CONTROLLER_BOARD_REV_F_ESP32_S3)
#include "boards/pop_up_controller_v10_rev_f_esp32_s3.h"
#elif defined(POPUP_CONTROLLER_BOARD_REV_F)
#include "boards/pop_up_controller_v10_rev_f.h"
#elif defined(POPUP_CONTROLLER_BOARD_REV_E_ESP32_S3)
#include "boards/pop_up_controller_v10_rev_e_esp32_s3.h"
#elif defined(POPUP_CONTROLLER_BOARD_REV_E)
#include "boards/pop_up_controller_v10_rev_e.h"
#elif defined(POPUP_CONTROLLER_BOARD_REV_C)
#include "boards/pop_up_controller_v10_rev_c.h"
#else
#include "boards/pop_up_controller_v10_rev_c.h"
#endif

#ifndef POPUP_CONTROLLER_FEATURE_WIFI
#error "Board profile must define POPUP_CONTROLLER_FEATURE_WIFI"
#endif
#ifndef POPUP_CONTROLLER_FEATURE_WEB_OTA
#error "Board profile must define POPUP_CONTROLLER_FEATURE_WEB_OTA"
#endif
#ifndef POPUP_CONTROLLER_FEATURE_DEBUG_BUTTON
#error "Board profile must define POPUP_CONTROLLER_FEATURE_DEBUG_BUTTON"
#endif
