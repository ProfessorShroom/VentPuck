# Beta Changelog

Release notes for beta versions. Full releases are in [CHANGELOG.md](CHANGELOG.md).

## 1.1.15.0b8

### Added
- Oil temperature on the **BMW E8x** setting when the car connects over KWP, such as an E82 1 Series. **This is still a best guess:** the value behaves like oil temperature in two engine scans, but hasn't been checked against a known reading, so don't rely on it or its warning yet. It's read every 5 seconds. If asking for it stops the normal readings, VentPuck turns it off and carries on without it.

## 1.1.15.0b7

### Changed
- Away from your saved Wi-Fi, the automatic update check no longer pauses the car readings. VentPuck now looks for your Wi-Fi with the readings running, and only pauses them if it finds it.
- Some adapters never answer when VentPuck tries to set up a secure connection, which held up the readings by about 30 seconds every time. VentPuck now remembers if an adapter works without one and skips that step. The first connection on this version still has the wait. If the adapter then stops working properly, VentPuck tries the secure connection again.

## 1.1.15.0b6

### Added
- The fault code scan now also reads pending codes, which are faults the car has noticed but not confirmed yet. They're shown in orange under "Pending codes found", taking turns with any stored codes.
- After a scan, the screen shows whether the engine light is on and how many codes the car says it has. If the car reports codes but VentPuck couldn't read any, it says so instead of "No fault codes".

### Changed
- Wi-Fi passwords are no longer kept in `settings.ini` on the SD card, only in the gauge's own memory. Any already on the card are moved to the gauge the first time it starts. You can still type one into `settings.ini`, and it's taken off the card once it's saved. If you move the card to another gauge, you'll need to enter the password again.
- `settings.ini` is written to a temporary file first, so losing power while it's being saved can't leave you with half a file.

### Fixed
- **Engine scan** could save the car's VIN in the log, as part of another reply. It now skips that request. If you ran the scan on 1.1.15.0b5, don't share that log publicly.

## 1.1.15.0b5

### Added
- **Engine scan (beta)** in the menu, for BMWs only, to help find readings such as oil temperature. It asks the engine computer for a range of values and saves the replies to the log, so turn on **SD logging** first. It only reads, and needs the car parked with the engine running. It takes a few minutes, and the normal readings stop until it's done. It's only in beta versions.

## 1.1.15.0b4

### Changed
- If a BMW connects over the older KWP connection, VentPuck now tries CAN too, which may be faster and give oil temperature. If the car doesn't answer over CAN, it goes back to KWP.

### Fixed
- On BMWs connected over KWP, such as an E82 1 Series, only the voltage worked. VentPuck's request for oil temperature stopped the car answering anything after it, so it's now only sent over CAN.
- Fault codes could be wrong or missing on cars that don't use CAN.

## 1.1.15.0b3

### Changed
- The settings menu now has an X that stays at the top while you scroll, so you can close it from anywhere in the list. It replaces the **Close** row.
- If you open **Adapter** during an update check, it now says it's waiting for the check to finish, and shows when you've tapped **Automatic**.

### Fixed
- Update checks often stopped with "Couldn't get the time", even with Wi-Fi connected. VentPuck now tries up to 3 times and switches between two time servers.

## 1.1.15.0b2

### Changed
- VentPuck keeps the quicker Bluetooth connection if the adapter asks for a slower one, which may make readings update faster. If the connection drops soon after that, or the adapter stops replying, VentPuck uses the adapter's speed until it's restarted.

### Fixed
- If VentPuck connected to the adapter before the ignition was on, some readings, such as oil temperature, stayed blank until it was restarted. It now checks the car again once it starts answering.

## 1.1.15.0b1

### Added
- **Adapter** in the menu, so you can choose your OBD adapter without editing `settings.ini`. It searches for adapters nearby, with the likely ones at the top. Once you've chosen one, VentPuck only connects to that one, even if another car nearby has an adapter with the same name. **Automatic** goes back to using any adapter, OBDLink first. The readings stop while the list is open, and it closes by itself if you don't touch it for a minute.
- New `adapter_address` setting, which the menu fills in when you choose an adapter. Leave it empty to go by `adapter_name`.

### Changed
These two were in 1.1.13.0b2, but not in 1.1.13.0 or 1.1.14.0, as they need more testing.

- VentPuck no longer waits for the adapter to acknowledge each request before listening for the reply, on adapters that allow it, which may make readings update faster. If the adapter stops replying this way, VentPuck goes back to waiting until it's restarted.
- The log now shows how many readings VentPuck gets each second, how long they take on average, and any change to the Bluetooth connection speed.

## 1.1.13.0b2

### Changed
- VentPuck no longer waits for the adapter to acknowledge each request before listening for the reply, on adapters that allow it, which may make readings update faster. If the adapter stops replying this way, VentPuck goes back to waiting until it's restarted.
- The log now shows how many readings VentPuck gets each second, how long they take on average, and any change to the Bluetooth connection speed.

## 1.1.13.0b1

### Added
- **Download log** on the Wi-Fi setup page, so you can get the log onto your phone without taking the SD card out. Turn on **SD logging** in the menu first. If the page that opens by itself won't download it, stay on VentPuck's Wi-Fi and open `192.168.4.1` in your normal browser.

### Changed
- VentPuck connects to the car sooner. It starts looking for the adapter during the boot animation instead of after it, stops looking as soon as it finds it instead of always taking 8 seconds, and no longer runs a 3 second speed test each time it connects.
- Readings should update faster. VentPuck asks the adapter for a quicker Bluetooth connection and picks up each reply as soon as it arrives. If the adapter can't keep up, VentPuck goes back to the normal connection until it's restarted.
- The figures on screen now refresh 20 times a second instead of 10.
- On BMWs that need a special request for oil temperature, it's now read every 5 seconds instead of every 2, so it holds up the other readings less. It's still read every 2 seconds when it's at or over your oil warning limit.
- Sliding between screens should be slightly smoother, and VentPuck no longer redraws parts of the screen that haven't changed.

## 1.1.8.0b4

### Changed
- The Wi-Fi icon at the top of the screen now only shows while VentPuck is checking for updates, instead of for the first 2 minutes. It's crossed out while VentPuck connects, shows normally once it's on Wi-Fi, and goes away when the check finishes. Before, it stayed crossed out after the check until the 2 minutes were up, which looked like something had gone wrong. If automatic updates are off or no Wi-Fi is set up, it doesn't show at all.
- The automatic update check now shows what it's doing in the text at the top of the screen, where it normally says "Looking for adapter...": connecting to Wi-Fi, checking for updates, and how far the download has got. When it's done it says "Up to date", "Update ready, restart to use it" or what went wrong, for 5 seconds.

## 1.1.8.0b3

### Changed
- The Wi-Fi icon at the top of the screen only shows for the first 2 minutes after VentPuck starts, or while Wi-Fi is connected. Wi-Fi is only on while VentPuck checks for updates, so the rest of the time it was always crossed out.
- VentPuck uses less memory to draw the screen, and Bluetooth only sets memory aside for one connection, since VentPuck only ever connects to one adapter. This leaves more room for downloading updates.

## 1.1.8.0b2

### Added
- Bluetooth and Wi-Fi icons at the top of the screen. Each one has a red line through it when it isn't connected. Bluetooth shows the connection to the OBD adapter. Wi-Fi is only on while VentPuck checks for updates, so it's crossed out the rest of the time.

## 1.1.8.0b1

### Fixed
- The automatic update check could find a new version but fail to download it, because it ran out of memory. The secure connection to GitHub now uses VentPuck's larger spare memory, so there's plenty of room for the download.
- The automatic update check now pauses the search for the OBD adapter while it runs, as well as the car readings. Before, it only paused once the car readings had started, so with no adapter found the Bluetooth search carried on during the check and used up memory and radio time.

## 1.1.7.0b3

### Changed
- Tapping the download badge at the top of the screen now restarts straight into the waiting update, the same as the menu item.
- The menu item for a waiting update is shorter, **Restart into** the new version, so it fits on one line.
- The log now notes when an update has been installed and is waiting for a restart.

## 1.1.7.0b2

### Added
- When the automatic update check has installed an update, a download badge appears at the top of the screen, so you know there's one waiting. **Check for updates now** in the menu becomes **Restart to update to** the new version, which restarts straight into it. Otherwise the new version runs the next time VentPuck starts, as before.

### Changed
- The automatic update check is back to how it worked in 1.1.6.0, as the 1.1.7.0b1 change held up start up. It runs in the background once the car is connected (or after 30 seconds without a car), pauses the readings while it checks, and installs the update quietly.

## 1.1.7.0b1

### Changed
- The automatic update check runs when VentPuck starts again, before it connects to the car, instead of in the background once the car is connected. The screen no longer freezes while it checks. The dashboard comes straight up and the text at the top shows what it's doing ("Connecting to Wi-Fi...", "Checking the time...", "Checking for updates..."). The car connection starts as soon as the check is done, which takes up to about 10 seconds when there's no Wi-Fi in range.
- If the check finds an update, it now shows the update screen with progress, installs it and restarts straight into the new version, like **Check for updates now**. Before, it installed silently and the new version only ran the next time VentPuck started, so it often looked like nothing had happened.
- The car readings are no longer paused for the update check, because the check is finished before the car connection starts.
- The automatic check tries Wi-Fi once instead of three times, so start up is never held up for long.

## 1.1.0.0b2

### Added
- Beta builds show a small β badge in the top left corner of every screen, as a reminder that you're running a test build.

### Changed
- The accent colour now works in colour mode too, not just dark mode. It changes the background gradient, text, icons, buttons, menu, boot animation and update screen. The purple accent keeps the classic look and still uses `colour1` and `colour2` from `settings.ini`.
- The **Accent** setting is now in the menu in both modes.

## 1.1.0.0b1

### Added
- New `adapter_name` setting, so adapters other than the OBDLink can be used. It matches part of the adapter's Bluetooth name (default `OBDLink`). Leave it empty to use the first BLE OBD adapter it finds.
- Support for adapters that use the FFE0/FFE1 Bluetooth serial service, which many ELM327 clones use, as well as the FFF0 one.

### Changed
- IAT is now labelled "Intake Air" on the home screen, its own screen and the start screen setting, to match Oil and Coolant.
- Oil, coolant, Intake Air and ambient temperatures are now read every 2 seconds and voltage every second, instead of on every cycle. That leaves more of the Bluetooth link for RPM, boost and speed, so they update faster, which also helps the 0-60 timer. A reading that's missing is retried sooner, so a new screen fills straight away.
- The automatic update check no longer holds up start up. It used to take up to about 35 seconds before the car connection started. Now it runs in the background once the adapter is connected (or after 30 seconds without a car). It installs any update it finds, and the new version runs the next time VentPuck starts. **Check for updates now** in the menu still works as before, with progress on screen.
- On the BMW, oil temperature (which takes about 10 adapter commands per read) no longer slows down every other reading.

### Fixed
- If the adapter disconnects, for example on a stall-start or a flaky adapter, VentPuck now reconnects in place instead of restarting. You no longer get the boot animation, sound and update check again.
- A reading that stops updating now shows `--` after 10 seconds, instead of freezing on the last value as if it were live. All readings clear when the adapter disconnects.
- One glitchy low throttle reading can no longer be saved as the closed-throttle position. The zero point now only moves after 5 low readings in a row.
- The serial console no longer calls itself "VentPuck OBDLink CX test".
- Fixed a possible random restart when a reply from the adapter arrived late. The reply buffer was shared between two tasks without a lock.
- A late reply to one command can no longer be read as the answer to the next one.
