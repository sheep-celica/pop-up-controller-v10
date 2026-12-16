#include "services/commands/commands_registry.h"

#include "services/commands/command_definitions.h"

namespace {
    const CommandDefinition kCommands[] = {
        kHelpCommandDefinition,
#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
        kBenchWifiCommandDefinition,
#endif
        kPrintDiagnosticTestsCommandDefinition,
        kClearDiagnosticTestsCommandDefinition,
        kPrintStatisticalDataCommandDefinition,
        kPrintPopUpTimingCalibrationCommandDefinition,
        kSavePopUpTimingCalibrationCommandDefinition,
        kPrintBatteryVoltageCalibrationCommandDefinition,
        kPrintEverythingCommandDefinition,
        kPrintErrorsCommandDefinition,
        kClearErrorsCommandDefinition,
        kClearStatisticalDataCommandDefinition,
        kClearAllNvsCommandDefinition,
        kFinalizeForShipmentCommandDefinition,
        kWriteManufactureDataCommandDefinition,
        kWriteBatteryVoltageCalibrationCommandDefinition,
        kReadBatteryVoltageCommandDefinition,
        kReadPotValuesCommandDefinition,
        kReadTemperatureCommandDefinition,
        kReadFaultsCommandDefinition,
        kWriteIdleTimeToPowerOffSecondsCommandDefinition,
        kWritePopUpMinStatePersistMsCommandDefinition,
        kWritePopUpSensingDelayUsCommandDefinition,
        kWriteSleepyEyeModeWithHeadlightsCommandDefinition,
        kWriteSleepyEyePositionOverrideCommandDefinition,
        kPrintPopUpMinStatePersistMsCommandDefinition,
        kPrintPopUpSensingDelayUsCommandDefinition,
        kPrintSleepyEyeModeWithHeadlightsCommandDefinition,
        kPrintSleepyEyePositionOverrideCommandDefinition,
        kPrintIlluminationFaultReportingCommandDefinition,
        kPrintBuildInfoCommandDefinition,
        kPrintRemoteInputPinsCommandDefinition,
        kPrintRemoteInputsWithHeadlightsCommandDefinition,
        kGetControllerStatusCommandDefinition,
        kGetExternalExpanderCommandDefinition,
        kGetRemoteModuleCommandDefinition,
        kPairRemoteCommandDefinition,
        kTestRemoteModuleTimingCommandDefinition,
        kTestRemoteWakeSignalCommandDefinition,
        kTestRemoteCarrierSenseCommandDefinition,
        kTestRemoteWorCommandDefinition,
        kGetIdleTimeToPowerOffCommandDefinition,
        kForceSleepCommandDefinition,
        kRebootCommandDefinition,
        kSetRemoteInputPinsCommandDefinition,
        kWriteRemoteInputsWithHeadlightsCommandDefinition,
        kWriteIlluminationFaultReportingCommandDefinition,
        kWinkCommandDefinition,
        kToggleCommandDefinition,
        kToggleSleepyEyeModeCommandDefinition,
        kClearPopUpTimingCalibrationCommandDefinition,
        kCalibrateMotorCurrentCommandDefinition,
        kSaveMotorCurrentCalibrationCommandDefinition,
        kPrintMotorCurrentCalibrationCommandDefinition,
        kTestMotorCurrentCommandDefinition,
        kPrintMotorStallProtectionCommandDefinition,
        kWriteMotorStallProtectionCommandDefinition,
        kPrintAdjustmentsCommandDefinition,
        kWriteAdjustmentsCommandDefinition,
    };
}

const CommandDefinition* get_command_registry(size_t& count)
{
    count = sizeof(kCommands) / sizeof(kCommands[0]);
    return kCommands;
}
