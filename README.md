<p align="center">
  <img src="VentPuck Logo.png" alt="VentPuck" height="300"/>
</p>

<p align="center">
<a href="https://github.com/ProfessorShroom/VentPuck/releases"><img alt="Release" src="https://img.shields.io/github/v/release/ProfessorShroom/VentPuck?label=release&style=for-the-badge"></a>
<a href="https://github.com/ProfessorShroom/VentPuck/actions/workflows/build.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/ProfessorShroom/VentPuck/build.yml?branch=main&label=build&style=for-the-badge"></a>
<img alt="ESP32-S3" src="https://img.shields.io/badge/ESP32-S3-E7352C?style=for-the-badge&logo=espressif&logoColor=white">
<img alt="LVGL" src="https://img.shields.io/badge/UI-LVGL-8A2BE2?style=for-the-badge">
<img alt="OBD2" src="https://img.shields.io/badge/OBD2-BLE-0078D4?style=for-the-badge">
<a href="https://github.com/ProfessorShroom/VentPuck/blob/main/LICENSE.md"><img alt="License" src="https://img.shields.io/badge/license-Personal_Use-blue?style=for-the-badge"></a>

## VentPuck

**_Copyright © Charlie Howard 2026 All rights reserved_**

A small round touch-screen gauge for your car's air vent. It reads live data from the OBD2 port over Bluetooth LE and shows it on a 1.75 inch AMOLED round display, running on an ESP32-S3.

Built for my Renault Megane 3 RS, with a generic OBD2 mode for other cars. Support for more cars can be added as people test it.

### Currently being tested on

- **Renault Megane 3 RS**
- **BMW E8x**


Releases and betas are on the [Releases](https://github.com/ProfessorShroom/VentPuck/releases) page. Anything marked **(beta)** below is only in the 1.1.15.0 betas so far.

### Features

- Swipe left and right between screens. The screen you were on last is remembered, so it boots back up into that screen.
- **Home** screen with four readings you choose, by default oil, coolant, boost and RPM.
- Single reading screens for boost, RPM, speed, battery voltage and intake air temperature, each with oil and coolant temperature always shown at the bottom.
- An **oil and coolant** screen that shows both temperatures large, and a **load and throttle** screen that shows engine load and throttle position together. Most cars report throttle position as 15% or so with your foot off, so VentPuck learns the closed position and shows that as 0%.
- **0-60 mph** timer (or 0-100 km/h if you use km/h). It arms itself when you scroll to it and reads speed at the full rate. Tap to reset, and your best time is saved.
- Outside air temperature at the top of every screen, which turns ice blue with a snowflake at 3°C or below. If the car doesn't report it, the battery voltage is shown instead on most screens. Both can be turned off with **Top reading** in the menu.
- **Shut down** in the menu turns VentPuck off. Tap the screen or cycle the power to start it again.
- **Fault codes** screen. Scan only runs when you press the button, and clearing codes is a tap and hold with a progress bar. It refuses to clear while the car is moving, or if it can't read the speed. **(beta)** It also shows pending codes, which the car has noticed but not confirmed yet, and whether the engine light is on.
- **Adapter** in the menu **(beta)**, to pick your OBD2 adapter from a list of the ones nearby.
- **Engine scan** in the menu **(beta)**, for BMWs only. It asks the engine computer which values it can read and saves the replies to the log, to help find readings such as oil temperature.
- Press and hold on any screen for the settings menu: car, speed, boost and temperature units, brightness, flip screen, top reading, start screen, home screen readings, boot animation, boot sound, dark mode, theme, oil and coolant warnings, Wi-Fi setup, auto update, update channel, SD logging, shut down and version.
- Dark mode with a pure black background, which suits the AMOLED.
- Colour mode, if you prefer, which by default uses my classic blue to purple gradient. You can configure any colours you want in the .ini file.
- A full-screen warning with a beep if the oil or coolant gets too hot, on any screen. Tap to clear it, and set the limits or turn it off in the menu.
- A choice of theme for the text, icons and buttons in either mode: purple, blue, cyan, green, yellow, orange, red, pink, white, BMW, BMW Modern or BMW Sport. In colour mode it changes the background gradient too, and the purple theme uses your own gradient colours from the .ini file. BMW makes all the text the orange of a classic BMW instrument cluster, BMW Modern makes the labels orange and the readings white, and BMW Sport makes the labels red and the readings white.
- Boot animation with your own logo. Put a `logo.png` on the SD card to replace the default. This must be no larger than 1024x1024 and 1MB in size. I would suggest around 700x700 maximum for speed.
- **Wi-Fi setup** from your phone. Scan a QR code on the screen, pick your network and enter the password, with no need for an SD card.
- **Download log** from the same page, so you can send the log for troubleshooting without taking the SD card out.
- OTA updates over Wi-Fi from GitHub, with a Release or Beta channel.

### Example screens and video

The boot screen, then in swipe order: Home, Boost, Oil and coolant, Intake air, RPM, Speed, Voltage, Load and throttle, 0-60 and Fault codes, then the settings menu.

Dark mode, the default:

<p align="center">
  <img src="images/ventpuckScreensDark.png" alt="VentPuck screens in dark mode"/>
</p>

Colour mode:

<p align="center">
  <img src="images/ventpuckScreens.png" alt="VentPuck screens in colour mode"/>
</p>

<p align="center">
  <a href="https://www.youtube.com/watch?v=7n88tk_M11s"><img src="https://img.youtube.com/vi/7n88tk_M11s/maxresdefault.jpg" alt="VentPuck in use (YouTube video)" width="700"/></a>
</p>

### Supported cars

| Setting | Car | What you get |
| --- | --- | --- |
| Megane 3 RS | Renault Megane 3 RS (X95) | Standard OBD2 readings plus oil temperature, boost, battery voltage and barometric pressure from the engine ECU. |
| Megane 4 RS | Renault Megane 4 RS (XFB) | Same requests as the Megane 3 RS: oil temperature, boost, battery voltage and barometric pressure from the engine ECU. Untested so far. |
| Clio 4 RS | Renault Clio 4 RS (X98) | Same requests as the Megane 3 RS: oil temperature, boost, battery voltage and barometric pressure from the engine ECU. Untested so far. |
| BMW E8x | BMW 1 Series E8x (E81 / E82 / E87 / E88) | Standard OBD2 readings plus an experimental oil temperature request to the engine computer, still being tested. No boost screen. If yours connects over KWP instead of CAN, use the beta, because on 1.1.14.0 only the voltage works. **(beta)** Oil temperature over KWP is a best guess and hasn't been checked against a known reading, so don't rely on it yet. |
| BMW E8x 135i/1M | BMW 135i and 1M (E82 / E88) | Same as BMW E8x, with the boost screen. |
| Generic Boost | Any turbo or supercharged car with OBD2 | Standard OBD2 readings only, so some screens such as oil temperature may show nothing. |
| Generic NA | Any naturally aspirated cars with OBD2 | Same as Generic Boost, without the boost screen. |

Changing the car restarts the gauge.

### Hardware

- **Display / controller** - a Waveshare ESP32-S3-Touch-AMOLED-1.75, which is an ESP32-S3 with a 1.75 inch AMOLED 466x466 round capacitive touch display.
- **OBD2 adapter** - any **BLE** ELM327-style Bluetooth OBD2 adapter. The ESP32-S3 doesn't support Bluetooth Classic, so Classic-only adapters won't work. I used the OBDLink CX as it supports a sleep function to reduce power drain when the car is parked for longer than a few days, but the cheaper ones will work fine.
- **Power** - 12 V to 5 V buck converter on a fuse piggyback, so the gauge turns on and off with the ignition. You could also use a USB C cable plugged in to the 12 V socket like a phone charger, but this is a lot less neat.
- **SD card (optional)** - for `settings.ini` and a custom `logo.png`. VentPuck works fine without one, and the on-screen menu saves your settings to the gauge itself, including your Wi-Fi details.

### Settings

Everything is optional. If there's an SD card, VentPuck creates a `settings.ini` on the first run, and the on-screen menu keeps it up to date.

```ini
vehicle=meganers3
adapter_name=OBDLink
update=true
update_channel=release
ssid=YourWifi
password=YourPassword
ssid2=YourWifi2
password2=YourPassword2
ssid3=YourWifi3
password3=YourPassword3
ssid4=YourWifi4
password4=YourPassword4
ssid5=YourWifi5
password5=YourPassword5
colour1=#1A0650
colour2=#3A12A8
speed_unit=mph
boost_unit=bar
temp_unit=C
oil_warning=130
coolant_warning=115
start_screen=last
home_items=oil,coolant,boost,rpm
brightness=80
flip_screen=false
top_reading=true
boot_animation=true
boot_sound=true
dark_mode=true
theme=purple
sd_log=false
```

| Key | Values |
| --- | --- |
| `vehicle` | `generic` (Generic Boost), `genericna` (Generic NA), `meganers3`, `clio4rs`, `megane4rs`, `bmwe8x`, `bmwe8xturbo` (135i / 1M) |
| `adapter_name` | Part of the adapter's Bluetooth name, not case sensitive (default `OBDLink`). With the default, VentPuck uses any other BLE OBD adapter if it can't find an OBDLink. With any other name, it only uses an adapter that matches. Leave it empty to use the first BLE OBD adapter it finds |
| `adapter_address` | **(beta)** Filled in when you choose an adapter in the menu, and then only that one is used. Leave it empty to go by `adapter_name` |
| `update` | `true` or `false`, whether to check for updates in the background after it starts |
| `update_channel` | `release` or `beta` |
| `ssid`, `password` | Your Wi-Fi, only used to check for updates, you can provide up to 5 different networks. See below for where the password is kept |
| `colour1`, `colour2` | Dial gradient as hex `#RRGGBB`, outer edge and middle, used with the `purple` theme |
| `speed_unit` | `mph` or `kph` |
| `boost_unit` | `bar`, `psi` or `kpa` |
| `temp_unit` | `C` or `F` |
| `oil_warning`, `coolant_warning` | Temperature in °C (always °C, whatever `temp_unit` is) that brings up the full-screen warning and beeps, 60 to 160, or `off`. Defaults 130 and 115 (also in the menu as **Oil warning** and **Coolant warning**) |
| `start_screen` | `last`, `home`, `boost`, `temps`, `rpm`, `speed`, `voltage`, `iat`, `load`, `zerosixty` or `faults` |
| `home_items` | Four of `boost`, `oil`, `coolant`, `rpm`, `speed`, `voltage`, `iat`, `load`, `throttle` |
| `brightness` | 5 to 100 |
| `flip_screen` | `true` or `false`, turns the display and touch upside down for a gauge that is mounted upside down (also in the menu as **Flip screen**) |
| `top_reading` | `true` or `false`, shows the outside temperature at the top of the screen, or the battery voltage if the car doesn't report it (also in the menu as **Top reading**) |
| `boot_animation` | `true` or `false` |
| `boot_sound` | `true` or `false`, a short chime through the speaker at start up |
| `dark_mode` | `true` or `false` (default `true`) |
| `theme` | Theme, in both dark and colour mode: `purple`, `blue`, `cyan`, `green`, `yellow`, `orange`, `red`, `pink`, `white`, `bmw` (all text BMW cluster orange), `bmwmodern` (orange labels, white readings) or `bmwsport` (red labels, white readings). The old `accent` key still works |
| `sd_log` | `true` or `false`, writes the serial output to `ventpuck.log` on the card (also in the menu as **SD logging**). See [Getting the log](#getting-the-log) |

VentPuck only ever joins your Wi-Fi to check for updates.

Up to 1.1.14.0, your Wi-Fi passwords are kept as plain text in `settings.ini`, even if you added them from your phone. **(beta)** From 1.1.15.0b6 they're only kept in the gauge's own memory, which isn't encrypted. You can still type one into `settings.ini`, and VentPuck moves it to the gauge the next time it starts. If you move the card to another gauge, you'll need to enter the password again.

### Wi-Fi setup

You can add your Wi-Fi from a phone, without taking the SD card out or even having one:

1. Press and hold on any screen to open the menu, then choose **Wi-Fi setup**. VentPuck restarts and shows a QR code.
2. Scan the code with your phone to join VentPuck's own Wi-Fi, or join it yourself with the name and password on the screen.
3. The setup page should open by itself. If it doesn't, scan the second code or go to `192.168.4.1` in your browser.
4. Pick your network, enter its password and choose **Save network**. You can save up to 5, and remove old ones.
5. Choose **Finish and restart VentPuck**.

VentPuck can't use 5 GHz networks. To use your phone's own hotspot, choose **Type the name...** and enter its name, because it can't be on while the phone is joined to VentPuck. Setup closes by itself after 5 minutes without being used, and its Wi-Fi password is different every time.

### Getting the log

The log helps to work out what's going on if something isn't working with your car or adapter. It needs an SD card in VentPuck, but you don't have to take it out:

1. Turn on **SD logging** in the menu, then use VentPuck as normal.
2. Open **Wi-Fi setup** in the menu and join VentPuck's Wi-Fi with your phone, as above.
3. Choose **Download log** at the bottom of the page. If nothing downloads, stay on VentPuck's Wi-Fi and open `192.168.4.1` in your normal browser, as the page that opens by itself often can't download files.
4. Choose **Finish and restart VentPuck**.

The log includes your Wi-Fi name and the names and addresses of nearby Bluetooth devices, so be careful where you share it. If you've run **Engine scan**, it may also include your car's VIN.

### Updates

Flash VentPuck over USB once, then it can update itself over Wi-Fi from the releases on this page. Add your Wi-Fi with **Wi-Fi setup** in the menu (or in `settings.ini`), then turn on **Auto update** in the menu (or set `update=true` in `settings.ini`). The check runs quietly in the background once VentPuck has connected to the car. Bluetooth and Wi-Fi share the same radio, so the readings pause while it checks, then carry on as normal. **(beta)** From 1.1.15.0b7 they only pause if one of your saved Wi-Fi networks is in range. If it finds a newer version, it downloads and installs it in the background, and a download badge appears at the top of the screen. The new version runs the next time VentPuck starts, or straight away if you tap the badge or choose **Restart into** in the menu. You can also run a check from the menu with **Check for updates now**, which shows progress on screen and restarts straight into the new version.

Release versions look like `1.0.0.0` and betas look like `1.0.0.0b1`. On the Release channel only releases are used. On the Beta channel a beta is only used if it's newer than the latest release, so if the release and beta are the same version, or the release is newer, you get the release. Betas are test builds that may be unstable, so choosing Beta in the menu shows a warning first.

If a new version crashes 3 times before it has run for 5 minutes, VentPuck goes back to the version you had before and skips that version from then on. Turning the ignition off or the car not connecting never causes this.

### Building

VentPuck is written in C++ with PlatformIO, LVGL and NimBLE-Arduino.

```bash
pio run -e ventpuck -t upload
```

### Changelog

#### Latest Update

**Version 1.1.14.0**

- **_1.1.14.0_** VentPuck now looks for any BLE OBD2 adapter if it can't find an OBDLink, so other adapters should connect without changing `adapter_name` in `settings.ini`. An OBDLink is still used first if there's one in range. If something it tries doesn't answer like an OBD adapter, it moves on to the next one. If you've set `adapter_name` to a different name, it still only uses an adapter that matches.
- **_1.1.14.0_** The README screenshots can be made again. The **Download log** change in 1.1.13.0 stopped them from building.


#### Older Updates

<details markdown="1">
<summary><strong>Version 1.x</strong></summary>

**Version 1.1.13.0**

- **_1.1.13.0_** **Download log** on the Wi-Fi setup page, so you can get the log onto your phone without taking the SD card out. Turn on **SD logging** in the menu first. If the page that opens by itself won't download it, stay on VentPuck's Wi-Fi and open `192.168.4.1` in your normal browser.
- **_1.1.13.0_** VentPuck connects to the car sooner. It starts looking for the adapter during the boot animation instead of after it, stops looking as soon as it finds it instead of always taking 8 seconds, and no longer runs a 3 second speed test each time it connects.
- **_1.1.13.0_** VentPuck asks the adapter for a quicker Bluetooth connection. If the adapter can't keep up, VentPuck goes back to the normal connection until it's restarted.
- **_1.1.13.0_** The figures on screen now refresh 20 times a second instead of 10.
- **_1.1.13.0_** On BMWs that need a special request for oil temperature, it's now read every 5 seconds instead of every 2, so it holds up the other readings less. It's still read every 2 seconds when it's at or over your oil warning limit.
- **_1.1.13.0_** Sliding between screens should be slightly smoother, and VentPuck no longer redraws parts of the screen that haven't changed.
- **_1.1.13.0_** The new way of sending requests from 1.1.13.0b2 isn't in this version, as it needs more testing.

**Version 1.1.12.0**

- **_1.1.12.0_** **Wi-Fi setup** in the menu. Add your Wi-Fi from your phone, without taking the SD card out or even having one. VentPuck shows a QR code to join its own Wi-Fi, then a page opens where you can pick your network and enter the password, or remove saved ones.
- **_1.1.12.0_** Wi-Fi names and passwords that start or end with a space, or have quotes around them, were changed when VentPuck saved its settings.

**Version 1.1.11.0**

- **_1.1.11.0_** Temperature warning. If the oil reaches 130°C (266°F) or the coolant reaches 115°C (239°F) for 2 seconds, the whole screen turns red with the temperature, and VentPuck beeps every 10 seconds, whichever screen you're on. Tap it to clear it. It stays cleared unless the temperature climbs another 5°C, or drops 5°C below the limit and goes over again. It also goes away by itself once it's 5°C below the limit.
- **_1.1.11.0_** **Oil warning** and **Coolant warning** in the menu set those limits or turn them off (`oil_warning` and `coolant_warning` in `settings.ini`).
- **_1.1.11.0_** New theme, **BMW Sport**: red labels, units and icons with white readings, like newer BMW displays in Sport mode (`bmwsport` in `settings.ini`).
- **_1.1.11.0_** If there are more than 9 fault codes, the screen now goes through them 9 at a time and shows how many there are, for example "Fault codes 1-9 of 14". Before, only the first 9 were shown, with no sign that there were more. Up to 32 codes are read, instead of 12.
- **_1.1.11.0_** VentPuck goes back to the previous version if an update starts without its spare memory (PSRAM), which is what went wrong in 1.1.8.0. Before, it only went back if the update kept crashing.
- **_1.1.11.0_** The orange in the **BMW** and **BMW Modern** themes is redder, to match the 605 nm light BMW uses.
- **_1.1.11.0_** Fault codes could be cleared while the car was moving. The speed isn't read on the fault codes screen, so after 10 seconds VentPuck no longer knew it and cleared the codes anyway. It now reads the speed from the car just before clearing, and doesn't clear if the car is moving or the speed can't be read.
- **_1.1.11.0_** Pressing Scan or Hold to clear with no car connected was remembered, and ran when the car next connected. It now says "Not connected to the car" and does nothing.
- **_1.1.11.0_** If a second update was installed within 5 minutes of the first one starting, the newer version wasn't protected by the automatic rollback.

**Version 1.1.10.1 / 1.1.10.0**

- **_1.1.10.1_** Workflow changes, now uses [ProfessorShroom[bot]](https://github.com/apps/professorshroom).
- **_1.1.10.0_** Oil and coolant temperatures change colour so you can tell at a glance when the engine is cold or too hot. They turn blue below 70°C (158°F) and red above 120°C (248°F) for oil or 110°C (230°F) for coolant, and stay their normal colour in between. This works everywhere the temperatures show: the home screen, the oil and coolant screen, and the strip along the bottom.

**Version 1.1.9.0**

- **_1.1.9.0_** The figures on screen no longer disappear while the automatic update check runs. The check pauses the car readings while it uses Wi-Fi, and after 10 seconds without new readings the figures used to go blank, then came back once the check finished. Now the last readings stay on screen during the check and update again as soon as it's done.

**Version 1.1.8.2 / 1.1.8.1 / 1.1.8.0**

- **_1.1.8.2_** 1.1.8.0 and 1.1.8.1 didn't turn on VentPuck's spare memory (PSRAM). That broke the boot logo, which showed as a white square, and stopped Wi-Fi updates from working, so those versions can't update themselves to this one. If you're on 1.1.8.0 or 1.1.8.1, install this version over USB.
- **_1.1.8.1_** A behind-the-scenes fix so the screenshots of VentPuck's screens build again. Nothing changes in how VentPuck works.
- **_1.1.8.0_** Bluetooth and Wi-Fi icons at the top of the screen. Each one has a red line through it when it isn't connected. Bluetooth shows the connection to the OBD adapter. Wi-Fi is only on while VentPuck checks for updates, so its icon only shows during the check: crossed out while VentPuck connects, normal once it's on Wi-Fi, and gone when the check finishes. If automatic updates are off or no Wi-Fi is set up, it doesn't show at all.
- **_1.1.8.0_** The automatic update check shows what it's doing in the text at the top of the screen, where it normally says "Looking for adapter...": connecting to Wi-Fi, checking for updates, and how far the download has got. When it's done it says "Up to date", "Update ready, restart to use it" or what went wrong, for 5 seconds.
- **_1.1.8.0_** The automatic update check could find a new version but fail to download it, because it ran out of memory. The secure connection to GitHub now uses VentPuck's larger spare memory, so there's plenty of room for the download.
- **_1.1.8.0_** The automatic update check now pauses the search for the OBD adapter while it runs, as well as the car readings. Before, it only paused once the car readings had started, so with no adapter found the Bluetooth search carried on during the check and used up memory and radio time.
- **_1.1.8.0_** VentPuck uses less memory to draw the screen, and Bluetooth only sets memory aside for one connection, since VentPuck only ever connects to one adapter. This leaves more room for downloading updates.
- **_1.1.8.0_** On 1.1.7.0 or older, the automatic update check may still run out of memory downloading this version, because the fix only takes effect once 1.1.8.0 is installed. If it doesn't update on its own, use **Check for updates now** in the menu.

**Version 1.1.7.0**

- **_1.1.7.0_** When the automatic update check has installed an update, a download badge appears at the top of the screen, so you know there's one waiting. Tap the badge, or choose **Restart into** the new version in the menu (where **Check for updates now** usually is), to restart straight into it. Otherwise the new version runs the next time VentPuck starts, as before.

**Version 1.1.6.0**

- **_1.1.6.0_** If an update keeps crashing, VentPuck goes back to the version you had before. A new version is on trial until it has run for 5 minutes in one go. If it crashes 3 times before then, VentPuck switches back to the previous version and won't install that version again, only a newer one. Turning the ignition off, a missing adapter or no car connection don't count as crashes, so they never cause a rollback. This protects updates from 1.1.6.0 onwards.
- **_1.1.6.0_** If the car connection locks up for a minute, VentPuck restarts itself instead of freezing with the last readings on screen.
- **_1.1.6.0_** Updates are only installed if GitHub provides a checksum for them, so a download can always be checked before it's installed.

**Version 1.1.5.0**

- **_1.1.5.0_** **Auto update** in the menu, which turns the automatic update check on or off. It was only in `settings.ini` before and was off by default, so the background check never ran unless you had set `update=true`. It takes effect the next time VentPuck starts.
- **_1.1.5.0_** The page dots at the bottom of the screen now follow the theme colour.

**Version 1.1.4.0**

- **_1.1.4.0_** **Brightness** in the menu now steps every 10%, from 10% to 100%, instead of every 20%.
- **_1.1.4.0_** The home screen readings, labels and icons are bigger and easier to read at a glance.

**Version 1.1.3.0**

- **_1.1.3.0_** Two new themes, **BMW** and **BMW Modern**. BMW makes all the text and icons the orange of a classic BMW instrument cluster. BMW Modern makes the labels, units and icons orange and the readings white.
- **_1.1.3.0_** **Accent** is now called **Theme**, in the menu and in `settings.ini` (`theme`). The colours work as before under the same names, and an existing `accent` setting is still read.
- **_1.1.3.0_** The VENT PUCK wordmark in the boot animation now follows the theme.
- **_1.1.3.0_** Dark mode is now on by default. If you've already set `dark_mode`, your setting is kept.
- **_1.1.3.0_** The automatic update check now pauses the car readings while it runs, and tries Wi-Fi up to three times. Bluetooth and Wi-Fi share the same radio, and with the readings running the check often couldn't connect or download, so updates only worked from **Check for updates now**. The readings show `--` during the check, then carry on as normal.

**Version 1.1.2.0**

- **_1.1.2.0_** The outside temperature turns ice blue with a snowflake at 3°C (37°F) or below, as a frost warning.
- **_1.1.2.0_** If the car doesn't report an outside temperature, the battery voltage is shown at the top instead. It's left out on the Voltage screen, on the home screen if Voltage is one of its readings, and on the 0-60 screen so the timer keeps its full speed.
- **_1.1.2.0_** **Top reading** in the menu (`top_reading` in `settings.ini`), which turns off the outside temperature and voltage at the top of the screen. It's on by default, and when it's off they aren't requested from the car for the top of the screen either.
- **_1.1.2.0_** **Shut down** in the menu, which disconnects from the adapter, turns the screen off and puts VentPuck to sleep. Tap the screen or cycle the power to start it again.
- **_1.1.2.0_** The outside temperature has moved from the top right to the top middle of every screen, with a thermometer icon, so it no longer crowds the large readings.
- **_1.1.2.0_** The β badge on beta builds has moved to the top middle too, next to the outside temperature.

**Version 1.1.1.0**

- **_1.1.1.0_** **Flip screen** in the menu (`flip_screen` in `settings.ini`), which turns the display and touch by 180 degrees for a gauge that is mounted upside down. It changes straight away, and the boot and update screens are flipped too.

**Version 1.1.0.0**

- **_1.1.0.0_** New `adapter_name` setting, so adapters other than the OBDLink can be used. It matches part of the adapter's Bluetooth name (default `OBDLink`). Leave it empty to use the first BLE OBD adapter it finds.
- **_1.1.0.0_** Support for adapters that use the FFE0/FFE1 Bluetooth serial service, which many ELM327 clones use, as well as the FFF0 one.
- **_1.1.0.0_** The accent colour now works in colour mode too, not just dark mode. It changes the background gradient, text, icons, buttons, menu, boot animation and update screen. The purple accent keeps the classic look and still uses `colour1` and `colour2` from `settings.ini`. The **Accent** setting is now in the menu in both modes.
- **_1.1.0.0_** IAT is now labelled "Intake Air" on the home screen, its own screen and the start screen setting, to match Oil and Coolant.
- **_1.1.0.0_** Oil, coolant, Intake Air and ambient temperatures are now read every 2 seconds and voltage every second, instead of on every cycle. That leaves more of the Bluetooth link for RPM, boost and speed, so they update faster, which also helps the 0-60 timer. A reading that's missing is retried sooner, so a new screen fills straight away.
- **_1.1.0.0_** The automatic update check no longer holds up start up. It used to take up to about 35 seconds before the car connection started. Now it runs in the background once the adapter is connected (or after 30 seconds without a car). It installs any update it finds, and the new version runs the next time VentPuck starts. **Check for updates now** in the menu still works as before, with progress on screen.
- **_1.1.0.0_** On the BMW, oil temperature (which takes about 10 adapter commands per read) no longer slows down every other reading.
- **_1.1.0.0_** If the adapter disconnects, for example on a stall-start or a flaky adapter, VentPuck now reconnects in place instead of restarting. You no longer get the boot animation, sound and update check again.
- **_1.1.0.0_** A reading that stops updating now shows `--` after 10 seconds, instead of freezing on the last value as if it were live. All readings clear when the adapter disconnects.
- **_1.1.0.0_** One glitchy low throttle reading can no longer be saved as the closed-throttle position. The zero point now only moves after 5 low readings in a row.
- **_1.1.0.0_** The serial console no longer calls itself "VentPuck OBDLink CX test".
- **_1.1.0.0_** Fixed a possible random restart when a reply from the adapter arrived late. The reply buffer was shared between two tasks without a lock.
- **_1.1.0.0_** A late reply to one command can no longer be read as the answer to the next one.

**Version 1.0.1.0**

- **_1.0.1.0_** Throttle position now learns your car's closed position and shows it as 0%, instead of around 15% with your foot off.
- **_1.0.1.0_** Load and throttle readings are now included in the serial and SD card log, along with the raw throttle value.

**Version 1.0.0.0 - Initial Release**

- **_1.0.0.0_** Initial Release of VentPuck

</details>
