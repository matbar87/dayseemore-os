# Custom cards, notifications and MQTT

**English** · [Polski](INTEGRATIONS-PL.md)

Everything works inside your home network. `IP` is the device address (e.g. `192.168.1.23` or `dayseemore.local`;
devices set up before version 0.8.4 keep the name `geekmagic.local` until you change it in the panel).
If the panel has a password, add the user `admin` and that password to the requests (`curl -u admin:password …`).
Ready examples with your device's address are in the panel: **Custom cards** and **Notifications**.

## Custom cards

A card is a screen of its own: a title, a big value with a unit, a description and a bar chart. Up to 6 cards; each is
shown for the time set for the "Custom cards" screen (panel → Screens).

```bash
curl -X POST http://IP/api/card -H "Content-Type: application/json" \
  -d '{"id":"power","title":"Power price","value":"42","unit":"c/kWh","text":"cheapest until 16:00","chart":[22,20,18,34,48,24],"mark":2,"warn":45}'
curl -X POST http://IP/api/card -d id=power -d remove=1     # remove
```

| Field | Meaning |
|---|---|
| `id` | card name; a card sent with the same `id` replaces the whole card |
| `title`, `value`, `unit`, `text` | texts (cut when too long); at least one of `title`, `value`, `text`, `chart` is needed |
| `chart` | numbers: an array or a string `"1,2,3"`; above 24 the neighbours are merged (the largest is shown) |
| `mark` | index of the highlighted bar, from 0 |
| `warn` | bars from this value up use the theme's warning colour |
| `min` | base of the chart (0 by default) |
| `ttl` | lifetime in seconds (a day by default) – a card nobody refreshes disappears |

Cards live only in RAM: after a restart they have to be sent again.

**From the Google script** (the same one as the calendar – [CALENDAR.md](CALENDAR.md)): add a second file to the Apps
Script project with a function named `cards()` that returns a list of such objects. The script can take the data from
anywhere (`UrlFetchApp`, Google Sheets…). Pasting a new version of the main script does not overwrite that file.
Before version 0.8.2 the function was named `karty()`: rename yours when you paste the new main script.

```js
function cards() {
  const sheet = SpreadsheetApp.openById('…').getSheets()[0];
  return [{ id: 'budget', title: 'Budget', value: sheet.getRange('B2').getValue(), unit: '€', text: 'left this month' }];
}
```

Then run **authorize** (when the function uses new Google services), deploy a new version and turn on
**Custom cards → Fetch cards from the Google script**.

Ready-made cards (trash collection, parcels, budget, departures, weather warnings, laundry…): [CARDS.md](CARDS.md).

## Notifications

```bash
curl -X POST http://IP/api/notify -d "title=Washing machine" -d "message=Laundry is done" -d time=30
curl -X POST http://IP/api/notify -d a=dismiss              # close the current one
```

| Field | Meaning |
|---|---|
| `title`, `message` | at least one of them |
| `from` | signature at the bottom of the screen |
| `time` | for how many seconds, 3–3600 (30 by default) |
| `priority` | `low` – not shown at night, `normal`, `high` – warning colour, full brightness, ahead of others in the queue |

The message takes over the screen, then the usual rotation returns. The queue holds 4; when it is full,
a high-priority message replaces the last ordinary one. A timer alarm goes first.

Home Assistant without MQTT (`configuration.yaml`):

```yaml
rest_command:
  smalltv_notify:
    url: http://IP/api/notify
    method: post
    content_type: application/json
    payload: '{"title":{{ title|tojson }},"message":{{ message|tojson }},"from":"Home Assistant"}'
```

## MQTT (Home Assistant)

Panel → **Notifications → MQTT**: broker address (e.g. the Mosquitto add-on), port, user and password. Home Assistant
discovers the device by itself and shows: screen choice, brightness, rotation, notification, timer and Pomodoro buttons,
and the state of the timer, Pomodoro and Wi-Fi signal. An empty broker field turns MQTT off.

Topics start with `dayseemore/<device name>/`:

| Topic | Payload |
|---|---|
| `status` | `online` / `offline` |
| `state` | JSON: `screen`, `brightness`, `rotation`, `timer`, `pomodoro`, `rssi` |
| `set/screen` | `weather`, `timer`, `stopwatch`, `calendar`, `forecast`, `next`, `pomodoro`, `mail`, `air`, `rates`, `tasks`, `reminders`, `day`, `network`, `card`, `rain` |
| `set/brightness`, `set/rotation` | `0`–`100`, `ON` / `OFF` (saved in the settings) |
| `set/notify` | plain text or JSON as above |
| `set/card` | card JSON; sent as retained it returns after the device restarts |
| `set/timer` | `start`, `pause`, `reset`, `dismiss` |
| `set/stopwatch` | `start`, `pause`, `reset` |
| `set/pomodoro` | `start`, `pause`, `reset`, `skip` |

The broker connection is **not encrypted** (there is not enough memory for TLS), so keep the broker in your home network.
The MQTT password is stored on the device; the panel never shows it and it is not part of the settings backup.

## Rain for 2 hours

Panel → **Weather → Rain for 2 hours**. 15-minute precipitation from Open-Meteo, refreshed every quarter of an hour. In
Central Europe and North America the data comes from models of that resolution, elsewhere Open-Meteo interpolates it from
hourly values. By default the screen joins the rotation only when it rains or will start within 2 hours.
