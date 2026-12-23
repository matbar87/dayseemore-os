# Dayseemore App (Android)

**English** · [Polski](README-PL.md)

Phone app for devices running [Dayseemore OS](../README.md) 0.7.0 or newer. It talks straight to the device over
your home Wi-Fi: no account, no cloud, no access from outside home. Android 8 or newer.

## What it does

* **Devices**: finds every GeekMagic SmallTV on the network (it checks the addresses of the Wi-Fi network the phone is
  on) and lists them with address and firmware version. A device is recognised by its chip number, so a new IP address
  or two devices with the same name are not a problem. Units with the stock firmware are listed too; the app can only
  open their page,
* **the panel of each device** inside the app, with all its settings,
* **settings entered once for several devices**: tick some or all of them and open the shared panel. Every "Save" in it
  goes to all the ticked devices; only the device name stays separate. Devices that did not answer are named and can be retried,
* **main screen**: live preview, previous / next screen, rotation, timer (5–45 min in one tap), Pomodoro, stopwatch,
  a message on the screen, brightness, due reminders. Colors come from the theme set on the device,
* **timer, stopwatch and Pomodoro settings one tap away** (the sliders icon on each card, or the digits): any length
  in hours, minutes and seconds, countdown to a date or starting at a set time (also repeating), stopwatch counting
  from a date, length of Pomodoro sessions and breaks, daily goal, name on the screen, length of the alarm,
* **without opening the app**: Quick Settings tiles (timer, Pomodoro), shortcuts under the icon, *Share → To the
  screen* and the same for selected text,
* **phone notifications** on the device's screen (only in the `full` variant, see below): off by default, only from the apps you choose, optionally without the
  content. One-time codes, silent notifications and those held by Do Not Disturb are skipped.

The main screen, tiles, shortcuts, messages and notifications work with the device chosen on the list.

## Download

[dayseemore-app.apk](https://github.com/matbar87/dayseemore-os/releases/download/app/dayseemore-app.apk) – always the
latest version, `basic` variant ([release page](https://github.com/matbar87/dayseemore-os/releases/tag/app)). A newer
APK installs over the older one and keeps the settings.

## Two variants

| Variant | Phone notifications | Installation |
|---|---|---|
| `basic` | no | straight from the APK file |
| `full` | yes | from a computer (`adb install`) or from Google Play |

Play Protect blocks installing from a file (browser, Drive, messaging app) any app that can read notifications, with the
message "App blocked to protect your device". That is why `basic` does not ask for this access at all. Both variants are
the same app: one replaces the other and keeps the settings, as long as they are signed with the same key.

## Privacy

The panel password and the list of apps are kept in the app's private storage and are excluded from backups. Before the
app sends a password or a notification it checks, without sending any data, that the chosen device is really there. The
connection is plain HTTP, because the device has no HTTPS: anyone on your Wi-Fi could read it.

## Building

JDK 17 or newer and the Android SDK (platform 36):

```
cd android
./gradlew test assembleBasicDebug   # app/build/outputs/apk/basic/debug/
./gradlew assembleFullDebug         # app/build/outputs/apk/full/debug/
```

A release build is signed only when `DAYSEEMORE_KEYSTORE` (path), `DAYSEEMORE_KEYSTORE_PASSWORD` and optionally
`DAYSEEMORE_KEY_ALIAS`, `DAYSEEMORE_KEY_PASSWORD` are set. The key is never kept in the repository.

**Publishing:** raise `versionCode` and `versionName`, update [RELEASE_NOTES.md](RELEASE_NOTES.md), build `basic`, run
`tools/update_app.sh <apk>` and commit. The script accepts only an APK signed with the same key as before, because phones
refuse any other as an update. After a merge to `main` the workflow `.github/workflows/app.yml` replaces the file in
Releases (tag `app`).

No libraries besides the Kotlin standard library. Font: Barlow (SIL OFL 1.1, `app/src/main/assets/OFL.txt`).
