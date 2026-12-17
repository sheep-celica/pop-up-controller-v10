# Diagnostic Recorder

On Wi-Fi boards, open **Diagnostic Recorder** from Home or Diagnostics. Use it while parked. Select **Start recording**, operate the controls normally, then choose **Download CSV**. The recorder observes normal operation and never commands movement. The headlights can still move in response to controls. All normal protections and the debug button's factory reset function remain active.

- Recording ends after 30 seconds. **Stop recording** keeps a shorter run.
- Closing the page or losing the connection does not cancel recording. Reopen the page for status and the event list.
- The controller keeps its running portal and idle power awake through recording and for another 60 seconds. An ongoing export can finish. Normal light-switch policy then resumes. If necessary, turn the switch OFF for five seconds and reconnect.
- Download before starting another run or powering off. Only the latest recording is kept in RAM. Sleep, restart or power loss can discard it.
- In bench mode the recorder observes available signals. It does not enable input actions or motors.

## Illumination

Illumination stays at full brightness for the entire recording. When recording ends, including an early stop, the current light-switch and brightness settings take over immediately. Check the portal for completion and overflow. On controllers without external LEDs, a continuous open load can still produce one error while fault reporting is enabled.

## Reading the CSV

The portal shows changes with elapsed time on the left. Select **Show snapshots** to include the starting and ending values. The previous state duration is available in the CSV.

Event rows are in observation order. Use sequence to break ties. Time is milliseconds from the start. Previous duration is the observed time in the previous state in milliseconds, including time before Start when known. A state already present at boot or first observation may have lasted longer. Snapshot and one-off event rows leave previous value and duration blank.

| Category | Meaning |
| --- | --- |
| INITIAL, FINAL prefixes | First known and ending values of available channels. A newly available channel can appear mid-run. |
| RAW, INPUT | Normalized input before and after debounce. 1 means logical high after polarity correction. Legacy receiver actions occur on falling edges. |
| STATE | Interpreted light switch (OFF, HOLD, HEAD), connection flags and remote pairing button samples |
| MOTOR | Per-side target, reported position, drive command (RUN, COAST, BRAKE), sleepy-eye or latched disable. TIMEOUT on a target also locks out motion. |
| FAULT, ERROR | Observed fault levels and firmware error reports |
| PRESS, REQUEST | Recognized remote press or wink request, including requests that may be inhibited |

The recorder uses existing samples. Short pulses can be missed. The radio receiver supplies discrete presses without release durations. Drive describes the command sent to the driver. Compare it with position feedback to check movement. The recorder does not sample continuous analog waveforms.

The seven event columns are sequence, time, category, source, previous value, new value and previous duration. The download and serial print end with 13 `METADATA` rows. These have blank sequence and time fields. Read the field name from `source` and its value from `new_value`. They include recording and controller IDs, board, firmware, start uptime, duration, completion reason, event and drop counts, and each motor's timeout and position filter at Start. The first 1,024 rows are retained, including snapshots. A nonzero dropped count indicates an incomplete log, possibly missing final snapshots.

At 115200 baud, `printDiagnosticTests` prints the completed CSV and `clearDiagnosticTests` clears the RAM recording. The older `scripts/plot_diagnostics.py` viewer expects legacy switch and motion records and cannot parse this CSV.
