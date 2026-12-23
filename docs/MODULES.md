# Modules and the Store

**English** · [Polski](MODULES-PL.md)

A module is a screen you add yourself in the panel: **Modules**. There are two kinds:

* **built in** (calendar, tasks, Gmail, Pomodoro, reminders, NBP rates, day of year, internet, notifications): the code is
  already in the firmware, installing only turns it on;
* **from the Store**: a short description is downloaded, no code. New modules appear without a firmware update. The device holds up to **8**.

![Panel: Modules](img/modules.png)

Installing shows the screen for 6 s in the rotation. Its order, time and hours are set in the panel under **Screens**. A module with nothing
to say (no aurora, no frost) hides by itself. Uninstalling removes the screen; built-in functions keep their settings.
After an update from version 0.9 everything you used stays installed.

The list comes from the repository **[dayseemore-store](https://github.com/matbar87/dayseemore-store)**. Your browser downloads it, so the browser needs
internet access.

## Where the data comes from

| Kind | How it works | What leaves your home |
|---|---|---|
| **ready data** | the Store asks a public source every hour and prepares small files; the device downloads one from GitHub | nothing (an ordinary file download) |
| **recipe** | the device asks the source itself and calculates the card | your approximate location (about 1 km), only in modules that need it; nothing for devices at home |
| **Google** | the card is made by your own Google script, the same one as the calendar | depends on the card: the panel says so under "Sends" |

Every module shows its source, licence and refresh interval. Only data that anyone may use without asking for consent is allowed.
The connection of a module does not check the server's certificate, because the ESP8266 does not have the memory for all of them. That is why modules
only read public data and never contain a password or key.

### Google cards

The panel puts the script together from the cards you chose. Adding a card that uses a service the script does not use yet (Gmail, Sheets, Drive…) needs
**pasting the script again**; the panel tells you when and shows the steps. Changing a card's settings or removing it does not.
First connect your Google account: [CALENDAR.md](CALENDAR.md).

## Your own module

Panel → Modules → **Your own module**: paste a description in JSON and choose **Save and show**. The card or an error appears at once.
**Insert an example** gives a small module that works without internet.

```json
{
  "id": "wind",
  "name": "Wind",
  "every": 30,
  "url": "http://api.open-meteo.com/v1/forecast?latitude=$lat&longitude=$lon&hourly=wind_gusts_10m&forecast_days=1&timezone=auto",
  "filter": { "hourly": { "wind_gusts_10m": true } },
  "let": ["max(h, 24, d.hourly.wind_gusts_10m[i])"],
  "if": "A >= 50",
  "card": {
    "title": "Strong wind",
    "value": "=round(A)",
    "unit": "km/h",
    "text": "peak at {imax(h, 24, d.hourly.wind_gusts_10m[i])}:00",
    "chart": "=list(0, 24, d.hourly.wind_gusts_10m[i])",
    "mark": "=h",
    "warn": 50
  }
}
```

| Field | Meaning |
|---|---|
| `id` | short name; saving a module with the same `id` replaces it |
| `name` | name in the panel, text or `{"pl": …, "en": …}` |
| `every` | how often to fetch, in minutes (1–1440); at least 15 for internet services, please |
| `url` | `http://` or `https://` (only servers that accept TLS 1.2 with the RSA key exchange); `$lat`, `$lon` = your location rounded to 0.01°, `$day` = today (2026-12-23). Without `url` the card is calculated from the time alone |
| `filter` | which fields of the answer to keep, in the [ArduinoJson](https://arduinojson.org/v7/how-to/deserialize-a-very-large-document/) form. Always give it for long answers: the device has about 30 KB of free memory |
| `p` | your own constants, read as `p.name` |
| `let` | up to 8 calculations; their results are `A`, `B` … `H` |
| `if` | the card is shown only when this is true |
| `card` | `title`, `value`, `unit`, `text`, `chart`, `mark`, `warn`, `min`, as in [custom cards](INTEGRATIONS.md) |

The whole description may have up to 2000 bytes. After an error the device tries again in 5 minutes; the previous card stays for three refresh intervals.

### Text and numbers

* `"=…"` – the whole field is one expression; numbers get the decimal mark of the chosen language;
* `"text {…} text"` – expressions inside braces; `{A|1}` = one decimal place;
* any text can have two versions: `{"pl": "…", "en": "…"}`.

### Expressions

| What | How |
|---|---|
| data | `d` = the answer, `p` = constants, `A`…`H` = results of `let`; `d.list[0].name`, `d['odd key']` |
| time and place | `h` = hour (0–23), `wd` = day of the week (0 = Sunday), `lat`, `lon` |
| operators | `+ - * / %`, `== != < <= > >=`, `&& \|\| !`, `a ? b : c`, `'text'` |
| functions | `round(x)` `floor(x)` `abs(x)` `len(list)` `has(field)` `min(a, b)` `max(a, b)` |
| loops | `name(from, to, expression)`, where `i` goes from `from` to `to` − 1 |

Loops: `min` `max` `sum` `avg`; `imin` `imax` – where the smallest or largest is; `cnt` – how many times the expression is true;
`first` – the first `i` for which it is true (−1 = none); `run`, `runlen` – where the longest unbroken stretch starts and how long it is;
`list` – bars for `chart`.

## Files with ready data

Without `card`, the address must return a timeline, so that the device downloads rarely and changes the card on time by itself:

```json
{ "until": 1798088400,
  "card": { "title": "Shop", "value": "open", "text": "until 21:00" },
  "at": [[1798056000, { "value": "closed", "text": "" }], [1798070000, null]] }
```

Times are Unix seconds. A step changes only the fields it names; `null` hides the card until the next step. After `until` the card disappears.
Keep the file under 4 KB.

## Sharing a module

Describe an idea or send a finished module in the [Store repository](https://github.com/matbar87/dayseemore-store/blob/main/CONTRIBUTING.md).
The test runs by itself; the owner approves each module by hand.

## For programs

| Request | Result |
|---|---|
| `GET /api/modules` | 8 places: `null` or `{"def", "on", "in", "error", "title", "value", "unit", "text"}`; `on` = the card has something to show, `in` = seconds to the next refresh |
| `POST /api/modules` `i=0…7`, `def=<JSON>` | saves a module; an empty `def` removes it |
| `POST /api/modules` `i=0…7` | refreshes now |

The module in place `i` has screen number 16 + `i` (`/api/screen`, settings `s16_…`–`s23_…`).
