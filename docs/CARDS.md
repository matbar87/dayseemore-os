# Ready-made custom cards

**English** · [Polski](CARDS-PL.md)

Cards that fill the "Custom cards" screen with data from your Google account and from open data services. No API keys.
You need the calendar script from [CALENDAR.md](CALENDAR.md), already connected to the device.

The same cards can be installed without any code: panel → **Modules** ([MODULES.md](MODULES.md)). There you fill in the settings in a form and every card has
its own screen. The files on this page are for those who want to change the code or show many cards on one screen.

There are two separate sets, use one of them:

* **English, for any country**: the `cards….gs` files, described on this page,
* **Polish, for Poland**: the `karty….gs` files, described in [CARDS-PL.md](CARDS-PL.md).

![Trash collection, parcels, weather warning, exchange rate, laundry, budget, public holiday, power price, meetings, bikes, habit, departures](img/cards.png)

## Cards

A card is on the display only when it has something to show. List as many as you like, the most important first:
the device gets the first 6 that are not hidden.

**[examples/cards.gs](../examples/cards.gs)**: the main file, always needed.

| Name | What it shows | When it is hidden | Source |
|---|---|---|---|
| `trash` | trash collection today (until 10:00) or tomorrow | no collection | calendar events with words such as "recycling" |
| `birthdays` | the next birthday | none within 14 days | Google Calendar and Contacts |
| `countdown` | days left to an event | no event with `#countdown` in its title or description | Google Calendar |
| `week` | hours of meetings this week, day by day | no meetings | calendars chosen in the panel |
| `departures` | the next bus, tram or train between two addresses | outside the hours you set | Google Maps |
| `warnings` | official weather warning (US and Germany only) | no warnings | US National Weather Service; DWD via Bright Sky |
| `frost` | whether the car windows will need scraping | morning above 5 °C | DWD via Bright Sky |
| `laundry` | the hours when laundry will dry outside | – | DWD via Bright Sky |
| `holiday` | the next public holiday | – | Nager.Date, over 100 countries |
| `rates` | exchange rate and its change over a month | – | European Central Bank via Frankfurter |
| `power` | day-ahead electricity price this hour, cheapest 2 hours | no price for the zone | Energy-Charts.info, Europe |
| `aurora` | chance of aurora within 24 hours | Kp below your threshold | NOAA SWPC |
| `quake` | the strongest earthquake nearby in 24 hours | none | USGS |
| `bikes` | bikes at the nearest station | no station within 5 km | the operator's GBFS feed |

**Add-ons**: take only those you want. Each one makes Google ask for access to another service.

| File | Cards | What to prepare |
|---|---|---|
| [cards-gmail.gs](../examples/cards-gmail.gs) | `parcels`: waiting for pickup or out for delivery; `bills`: the nearest due date | for `bills`: a Gmail label **Bills**; remove it from an e-mail after paying |
| [cards-sheets.gs](../examples/cards-sheets.gs) | `budget`, `habit`, `weight`, `stocks` | run **prepareSheet** once; the log shows the address of your new spreadsheet |
| [cards-drive.gs](../examples/cards-drive.gs) | `storage`: Google account more than 80% full | editor: **Services + → Google Drive API → Add** |
| [cards-youtube.gs](../examples/cards-youtube.gs) | `youtube`: subscribers and daily views of a channel | editor: **Services + → YouTube Data API v3 → Add** |

## Installation

1. Open your calendar project at [script.google.com](https://script.google.com). If the calendar script in it comes from a panel older
   than 0.8.3, first paste the current one (panel → **Settings → Google account**).
2. **Files + → Script**, name it `Cards`. Delete what is there and paste the whole [cards.gs](../examples/cards.gs)
   (on GitHub: the **Copy raw file** button). Remove your own `cards()` function if you have one: there can be only one.
3. Add each add-on the same way, as a separate file, and do what the table above says.
4. At the top of `Cards` fill in the **SET THIS UP** section: the list of cards (`MY_CARDS`), coordinates, country, units.
   Remove the cards you do not need from the list. Add-on settings are at the top of their files.
5. Select the **authorize** function, click **Run** and allow access. The log shows the finished cards,
   those waiting in the queue and errors.
6. **Deploy → Manage deployments → Edit → Version: New version → Deploy**. Repeat this step after every change in the script.
7. In the device panel: **Custom cards → Fetch cards from the Google script**, every 15 minutes (every 5 for `departures` and `bikes`).

How long a card stays on the display: panel → **Screens → Custom cards → Time (s)**. The time is the same for every card.

## Adding data to the spreadsheet

The easiest way on a phone is a form: in the spreadsheet choose **Tools → Create a new form**, add the questions and
put its link on the home screen. Answers go to a new tab with the date in the first column. Enter the name of that tab in
`cards-sheets.gs` (`tab: '…'`), and make sure that the next columns are in the order given in the comments.

## Good to know

* **Privacy**: the script runs in your Google account and its result goes only to your device. The weather and earthquake
  services get the coordinates from the settings, so you can enter them approximately. Pickup codes from e-mails are never shown.
* Google describes the permissions broadly ("read, compose, send…"), because it has no narrower ones for scripts. The cards
  only read; the exceptions are `prepareSheet`, which creates one spreadsheet, and a short history kept in the script's own storage.
* `parcels` and `bills` look for typical phrases in English e-mails. Companies change them, so you may need to add your courier
  or its wording at the top of the file.
* `frost` and `laundry` are simple rules computed from the forecast, not a guarantee. `warnings` does not replace official alerts.
* `power` is the wholesale price without taxes and fees. It matters for dynamic tariffs.
* `departures` depends on the public transport data that Google Maps has for your city.
* `bikes`: find the "Auto-Discovery URL" of your city in the [list of GBFS systems](https://github.com/MobilityData/gbfs/blob/master/systems.csv).
* When a service does not respond, the previous card stays for a while and then disappears. The others keep working.
* The display has Latin letters without accents (plus Polish ones), so "Café" becomes "Cafe".

## Your own card

Put your own cards in another file. They are cached and queued like the ready-made ones:

```js
const MY_OWN_CARDS = {
  sample: {
    minutes: 60,                                              // how long the result is valid, up to 60
    urls: t => ['https://api.example.com/data.json'],         // optional, must return JSON
    make: ([data], t) => data.count ? { title: 'Example', value: data.count, unit: 'pcs', text: 'description' } : null
  }
};
```

Then add `'sample'` to `MY_CARDS`. All fields of a card: [INTEGRATIONS.md](INTEGRATIONS.md).
Tests of both sets on simulated Google services: `node tools/test_cards/test.js`.

## Sources and licences

Deutscher Wetterdienst via [Bright Sky](https://brightsky.dev) (CC BY 4.0, processed) ·
[NOAA SWPC](https://www.swpc.noaa.gov), [US National Weather Service](https://www.weather.gov) and [USGS](https://earthquake.usgs.gov) (public domain) ·
[Energy-Charts.info](https://energy-charts.info) (the licence is given in each reply; for DE-LU and FR: CC BY 4.0, Bundesnetzagentur | SMARD.de) ·
[Nager.Date](https://date.nager.at) · [Frankfurter](https://frankfurter.dev), European Central Bank rates · GBFS feeds under the terms of each operator.
