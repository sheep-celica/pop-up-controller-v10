# Pop-up Controller V10

Firmware and reference source for the Pop-up Controller V10 board.

This controller is designed for 5th generation Toyota Celica T18 models as a direct replacement for the factory Light Retractor Relay. The hardware and firmware should also be usable on other pop-up headlight cars with a custom wiring adapter, but no other cars are officially supported yet.

<img width="1135" height="965" alt="image" src="https://github.com/user-attachments/assets/925224f6-b446-4e65-b00a-84bbccb6659c" />


## Compatibility

- Primary target: T18 Toyota Celica / 5th generation Celica
- Intended use: direct replacement for the factory Light Retractor Relay
- Possible other pop-up headlight cars that could be compatible:
  - T16 Toyota Celica
  - AW11 Toyota MR2
  - SW20 Toyota MR2
  - AE92 Toyota Corolla
  - A70 Toyota Supra

### Light retractor relays

Most of the above mentioned cars had multiple light retractor relays depending on the configuration.  
Some of these relays are quite different (12-pin vs 18-pin connectors for example)  

On older vehicles like the A60 Celica the system is split up into 2 or 3 different modules. My controller could still somewhat work here, but individual headlight winking would require significant effort (almost always routing additional wires between engine bay and the cabin)

Here is a list of relay part numbers that I found + compability evaluation

| OEM relay PN | Vehicle                               | Connector  | Compatibility                       |
|--------------|---------------------------------------|------------|-------------------------------------|
| 85906-17010  | MR2 SW20                              | 12P        | 🟢 Likely compatible                |
| 85906-17050  | MR2 SW20                              | Likely 12P | 🟢 Likely compatible                |
| 85906-17020  | MR2 SW20                              | 18P        | 🟠 Additional adapter board required |
| 85906-20010  | Celica T18 JDM                        | 12P        | 🟢 Likely compatible                |
| 85906-20020  | Celica T18 EU                         | 12P        | ✅ Confirmed                        |
| 85906-20050  | Celica T18 USDM                       | 12P        | 🟢 Likely compatible                |
| 85964-17010  | Corolla AE92                          | 12P        | 🟢 Likely compatible                |
| 85964-20012  | Celica T16 / Supra A70 / Corolla AE92 | 18P        | 🟠 Additional adapter board required |
| 85964-14080  | Supra A70 / Corolla AE92              | 18P        | 🟠 Additional adapter board required |
| 85964-20011  | Celica T16 / Supra A70                | 18P        | 🟠 Additional adapter board required |
| 85964-17010  | Celica T16 EU/JDM                     | 12P        | 🟢 Likely compatible                |
| 85964-20010  | Celica T16                            | Likely 18P | 🟠 Additional adapter board required |
| 85964-17010  | MR2 AW11                              | 12P        | 🟢 Likely compatible                |

## Hardware Overview

At a high level, the controller is built around an ESP32 module and supporting parts that handle motor control, sensing, I/O expansion, power protection, and diagnostics.  
Exact components and capabilities vary by board revision.  

Some notable hardware in the current design:

- ESP32-S3 as the main controller with Wi-Fi 
- DRV8873H-Q1 motor drivers with IPROPI current sensing and integrated fault reporting
- TCA6408A fault and diagnostic I/O expander for motor, sensing, illumination, and local-input fault signals
- LMR51610XQDBVRQ1 step down buck for 3.3V supply
- TPS1H200AQDGNRQ1 smart switches for illumination and position sensing power
- LM2903BQDRQ1 comparator for position sensing of both pop-ups
- SM8S20CA as the main TVS protection diode
- LM74700QDBVRQ1 ideal diode controller

## Wi-Fi Portal

Revision F ESP32-S3 and experimental Revision E builds (ESP32 and ESP32-S3) provide a Wi-Fi portal.

**First boot** ? A controller without a stored Wi-Fi password starts an open network. On an isolated bench, set a password under Configuration ? Wi-Fi, restart and verify that the network requires it.

After connecting to the network, the following web page can be accessed in a browser  

`http://controller.local/`

The web page provides many options to read and adjust controller data.  
It also offers a basic health check, factory reset and firmware upgrade.  

### Restriction

The Wi-Fi network is only broadcasted while the controller is not in sleep and while the light-switch remains in the `OFF` position.  
Switching the light-switch to any other position will shut the Wi-Fi network down until the switch returns to the `OFF` position.
