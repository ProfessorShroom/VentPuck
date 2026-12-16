# Changelog

## 1.1.14.0

### Added
- VentPuck now looks for any BLE OBD2 adapter if it can't find an OBDLink, so other adapters should connect without changing `adapter_name` in `settings.ini`. An OBDLink is still used first if there's one in range. If something it tries doesn't answer like an OBD adapter, it moves on to the next one. If you've set `adapter_name` to a different name, it still only uses an adapter that matches.

### Fixed
- The README screenshots can be made again. The **Download log** change in 1.1.13.0 stopped them from building.

## 1.1.13.0

### Added
- **Download log** on the Wi-Fi setup page, so you can get the log onto your phone without taking the SD card out. Turn on **SD logging** in the menu first. If the page that opens by itself won't download it, stay on VentPuck's Wi-Fi and open `192.168.4.1` in your normal browser.

### Changed
- VentPuck connects to the car sooner. It starts looking for the adapter during the boot animation instead of after it, stops looking as soon as it finds it instead of always taking 8 seconds, and no longer runs a 3 second speed test each time it connects.
- VentPuck asks the adapter for a quicker Bluetooth connection. If the adapter can't keep up, VentPuck goes back to the normal connection until it's restarted.
- The figures on screen now refresh 20 times a second instead of 10.
- On BMWs that need a special request for oil temperature, it's now read every 5 seconds instead of every 2, so it holds up the other readings less. It's still read every 2 seconds when it's at or over your oil warning limit.
- Sliding between screens should be slightly smoother, and VentPuck no longer redraws parts of the screen that haven't changed.
- The new way of sending requests from 1.1.13.0b2 isn't in this version, as it needs more testing.

## 1.1.12.0

### Added
- **Wi-Fi setup** in the menu. Add your Wi-Fi from your phone, without taking the SD card out or even having one. VentPuck shows a QR code to join its own Wi-Fi, then a page opens where you can pick your network and enter the password, or remove saved ones.

### Fixed
- Wi-Fi names and passwords that start or end with a space, or have quotes around them, were changed when VentPuck saved its settings.

## 1.1.11.0

### Added
- Temperature warning. If the oil reaches 130°C (266°F) or the coolant reaches 115°C (239°F) for 2 seconds, the whole screen turns red with the temperature, and VentPuck beeps every 10 seconds, whichever screen you're on. Tap it to clear it. It stays cleared unless the temperature climbs another 5°C, or drops 5°C below the limit and goes over again. It also goes away by itself once it's 5°C below the limit.
- **Oil warning** and **Coolant warning** in the menu set those limits or turn them off (`oil_warning` and `coolant_warning` in `settings.ini`).
- New theme, **BMW Sport**: red labels, units and icons with white readings, like newer BMW displays in Sport mode (`bmwsport` in `settings.ini`).
- If there are more than 9 fault codes, the screen now goes through them 9 at a time and shows how many there are, for example "Fault codes 1-9 of 14". Before, only the first 9 were shown, with no sign that there were more. Up to 32 codes are read, instead of 12.
- VentPuck goes back to the previous version if an update starts without its spare memory (PSRAM), which is what went wrong in 1.1.8.0. Before, it only went back if the update kept crashing.

### Changed
- The orange in the **BMW** and **BMW Modern** themes is redder, to match the 605 nm light BMW uses.

### Fixed
- Fault codes could be cleared while the car was moving. The speed isn't read on the fault codes screen, so after 10 seconds VentPuck no longer knew it and cleared the codes anyway. It now reads the speed from the car just before clearing, and doesn't clear if the car is moving or the speed can't be read.
- Pressing Scan or Hold to clear with no car connected was remembered, and ran when the car next connected. It now says "Not connected to the car" and does nothing.
- If a second update was installed within 5 minutes of the first one starting, the newer version wasn't protected by the automatic rollback.

## 1.1.10.1

### Changed
- Workflow changes, now uses [ProfessorShroom[bot]](https://github.com/apps/professorshroom).

## 1.1.10.0

### Added
- Oil and coolant temperatures change colour so you can tell at a glance when the engine is cold or too hot. They turn blue below 70°C (158°F) and red above 120°C (248°F) for oil or 110°C (230°F) for coolant, and stay their normal colour in between. This works everywhere the temperatures show: the home screen, the oil and coolant screen, and the strip along the bottom.

## 1.1.9.0

### Fixed
- The figures on screen no longer disappear while the automatic update check runs. The check pauses the car readings while it uses Wi-Fi, and after 10 seconds without new readings the figures used to go blank, then came back once the check finished. Now the last readings stay on screen during the check and update again as soon as it's done.

## 1.1.8.2

### Fixed
- 1.1.8.0 and 1.1.8.1 didn't turn on VentPuck's spare memory (PSRAM). That broke the boot logo, which showed as a white square, and stopped Wi-Fi updates from working, so those versions can't update themselves to this one. If you're on 1.1.8.0 or 1.1.8.1, install this version over USB.

## 1.1.8.1

### Fixed
- A behind-the-scenes fix so the screenshots of VentPuck's screens build again. Nothing changes in how VentPuck works.

## 1.1.8.0

### Added
- Bluetooth and Wi-Fi icons at the top of the screen. Each one has a red line through it when it isn't connected. Bluetooth shows the connection to the OBD adapter. Wi-Fi is only on while VentPuck checks for updates, so its icon only shows during the check: crossed out while VentPuck connects, normal once it's on Wi-Fi, and gone when the check finishes. If automatic updates are off or no Wi-Fi is set up, it doesn't show at all.
- The automatic update check shows what it's doing in the text at the top of the screen, where it normally says "Looking for adapter...": connecting to Wi-Fi, checking for updates, and how far the download has got. When it's done it says "Up to date", "Update ready, restart to use it" or what went wrong, for 5 seconds.

### Fixed
- The automatic update check could find a new version but fail to download it, because it ran out of memory. The secure connection to GitHub now uses VentPuck's larger spare memory, so there's plenty of room for the download.
- The automatic update check now pauses the search for the OBD adapter while it runs, as well as the car readings. Before, it only paused once the car readings had started, so with no adapter found the Bluetooth search carried on during the check and used up memory and radio time.

### Changed
- VentPuck uses less memory to draw the screen, and Bluetooth only sets memory aside for one connection, since VentPuck only ever connects to one adapter. This leaves more room for downloading updates.
- On 1.1.7.0 or older, the automatic update check may still run out of memory downloading this version, because the fix only takes effect once 1.1.8.0 is installed. If it doesn't update on its own, use **Check for updates now** in the menu.

## 1.1.7.0

### Added
- When the automatic update check has installed an update, a download badge appears at the top of the screen, so you know there's one waiting. Tap the badge, or choose **Restart into** the new version in the menu (where **Check for updates now** usually is), to restart straight into it. Otherwise the new version runs the next time VentPuck starts, as before.

## 1.1.6.0

### Added
- If an update keeps crashing, VentPuck goes back to the version you had before. A new version is on trial until it has run for 5 minutes in one go. If it crashes 3 times before then, VentPuck switches back to the previous version and won't install that version again, only a newer one. Turning the ignition off, a missing adapter or no car connection don't count as crashes, so they never cause a rollback. This protects updates from 1.1.6.0 onwards.
- If the car connection locks up for a minute, VentPuck restarts itself instead of freezing with the last readings on screen.

### Changed
- Updates are only installed if GitHub provides a checksum for them, so a download can always be checked before it's installed.
## 1.1.5.0

### Added
- **Auto update** in the menu, which turns the automatic update check on or off. It was only in `settings.ini` before and was off by default, so the background check never ran unless you had set `update=true`. It takes effect the next time VentPuck starts.

### Changed
- The page dots at the bottom of the screen now follow the theme colour.

## 1.1.4.0

### Changed
- **Brightness** in the menu now steps every 10%, from 10% to 100%, instead of every 20%.
- The home screen readings, labels and icons are bigger and easier to read at a glance.

## 1.1.3.0

### Added
- Two new themes, **BMW** and **BMW Modern**. BMW makes all the text and icons the orange of a classic BMW instrument cluster. BMW Modern makes the labels, units and icons orange and the readings white.

### Changed
- **Accent** is now called **Theme**, in the menu and in `settings.ini` (`theme`). The colours work as before under the same names, and an existing `accent` setting is still read.
- The VENT PUCK wordmark in the boot animation now follows the theme.
- Dark mode is now on by default. If you've already set `dark_mode`, your setting is kept.
- The automatic update check now pauses the car readings while it runs, and tries Wi-Fi up to three times. Bluetooth and Wi-Fi share the same radio, and with the readings running the check often couldn't connect or download, so updates only worked from **Check for updates now**. The readings show `--` during the check, then carry on as normal.

## 1.1.2.0

### Added
- The outside temperature turns ice blue with a snowflake at 3°C (37°F) or below, as a frost warning.
- If the car doesn't report an outside temperature, the battery voltage is shown at the top instead. It's left out on the Voltage screen, on the home screen if Voltage is one of its readings, and on the 0-60 screen so the timer keeps its full speed.
- **Top reading** in the menu (`top_reading` in `settings.ini`), which turns off the outside temperature and voltage at the top of the screen. It's on by default, and when it's off they aren't requested from the car for the top of the screen either.
- **Shut down** in the menu, which disconnects from the adapter, turns the screen off and puts VentPuck to sleep. Tap the screen or cycle the power to start it again.

### Changed
- The outside temperature has moved from the top right to the top middle of every screen, with a thermometer icon, so it no longer crowds the large readings.
- The β badge on beta builds has moved to the top middle too, next to the outside temperature.


## 1.1.1.0

### Added
- **Flip screen** in the menu (`flip_screen` in `settings.ini`), which turns the display and touch by 180 degrees for a gauge that is mounted upside down. It changes straight away, and the boot and update screens are flipped too.


## 1.1.0.0

### Added
- New `adapter_name` setting, so adapters other than the OBDLink can be used. It matches part of the adapter's Bluetooth name (default `OBDLink`). Leave it empty to use the first BLE OBD adapter it finds.
- Support for adapters that use the FFE0/FFE1 Bluetooth serial service, which many ELM327 clones use, as well as the FFF0 one.

### Changed
- The accent colour now works in colour mode too, not just dark mode. It changes the background gradient, text, icons, buttons, menu, boot animation and update screen. The purple accent keeps the classic look and still uses `colour1` and `colour2` from `settings.ini`. The **Accent** setting is now in the menu in both modes.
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


## 1.0.1.0

### Changed
- Throttle position now learns your car's closed position and shows it as 0%, instead of around 15% with your foot off.
- Load and throttle readings are now included in the serial and SD card log, along with the raw throttle value.

## 1.0.0.0 - Initial Release

### Added
- Initial Release of VentPuck
