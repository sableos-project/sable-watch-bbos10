# Changelog

All notable changes to Sable Watch for BlackBerry 10 are listed here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and the project uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.2.1] - 2026-12-22

Confirmed between a Leap and a Galaxy Watch 7: pairing, alerts over Bluetooth,
and alerts, steps and battery over Wi-Fi. The watch app is unchanged and stays at 0.2.0.

### Added

- **Connect** on the phone finds and pairs the watch, without the phone's
  Bluetooth settings.

### Fixed

- Bluetooth LE: the scan failed at start and was then refused as busy for as
  long as the service ran. The phone now waits for the Bluetooth library,
  and withdraws a stale scan.
- A watch that is not paired is reported as such, instead of "No data".

## [0.2.0] - 2026-12-22

First version in this repository. Compared with the 0.1.0 prototype:

### Added

- Bluetooth Classic link (RFCOMM). The documents described it, but neither
  side had it.
- Wi-Fi without Bluetooth: the watch finds the phone with a UDP broadcast.
- Both apps show the state of each link and why the last attempt failed.
- Logs in the phone's documents folder.
- Tests that hold the Kotlin and C++ sides to the same frames.

### Changed

- The watch address is optional; the paired watch is found by its name.
- Wi-Fi is used when asked for or when Bluetooth drops, to save battery.
- Sensor permissions on the watch are optional and no longer block the link.

### Fixed

- Bluetooth LE: the phone dialled the watch's public address, but Wear OS
  advertises under a changing random one. It now uses the address it finds
  in the scan.
- Bluetooth LE: the phone never turned notifications on, so the watch could
  not have sent anything.
- Bluetooth LE: the watch dropped data by not waiting for each notification,
  and took its own Android phone for the BlackBerry.
- Wi-Fi: the watch lacked `CHANGE_NETWORK_STATE`, and its connection went
  through the paired Android phone instead of the Wi-Fi network.
- The phone's service lacked `_sys_headless_nostop`, without which the
  system stops it soon after it starts.
- Health data never reached the database: the two sides used different names
  for the same fields. App names in alerts had the same fault.
- The watch app crashed at boot (`BootReceiver` did not exist).
- The phone's service crashed when the watch reconnected over Wi-Fi, and
  could deadlock when a send failed.

### Removed

- Health messages sent to the paired Android phone: no app there reads them.
- Unused permissions on both devices.
