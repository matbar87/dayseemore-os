# Dayseemore Store

*[Po polsku](README-PL.md)*

Modules for [Dayseemore OS](https://github.com/matbar87/dayseemore-os), the open firmware for the GeekMagic SmallTV Ultra.
You install them in the panel of the device: **Modules**. A new module appears there without a firmware update.

![Cards: electricity price, aurora, exchange rate, pollen](preview.png)

## How it works

| Kind | Where the data comes from | Examples |
|---|---|---|
| **ready data** | this repository asks a public source, prepares short files and puts them in the branch [`data`](../../tree/data); the device downloads one file | electricity price, aurora, holidays, exchange rates |
| **recipe** | the device asks the source itself and calculates the card | frosty windscreen, laundry, pollen, Shelly and Tasmota plugs |
| **Google** | the user's own Google script; the panel puts it together from the chosen cards | trash collection, parcels, bills, budget, weather warnings |

* The device sends nothing here: it only downloads files, like a browser. GitHub is just the place where the files are kept.
* Recipes that depend on the place send its coordinates to the weather service, rounded to about 1 km.
* Google cards run in the user's own Google account. E-mails, calendars and sheets never come to this repository.
* Only data that anyone may use without asking for consent. Every module names its source and licence. When a source closes or
  changes its licence, its module disappears from the catalogue by itself.

## In the repository

```
modules/      one file per module: names, description, source, settings, definition
feeds/        ready data: how to prepare it (JavaScript, no dependencies)
google.gs     the cards that need Google
img/          previews, drawn by the code of the device
test/         tests on the real screen engine and on simulated Google services
build.js      makes the catalogue and the data: node build.js <previous> <output>
```

The workflow [`data`](.github/workflows/data.yml) runs every hour. The format of a definition is described in
[docs/MODULES.md](https://github.com/matbar87/dayseemore-os/blob/main/docs/MODULES.md).

## Your own module

* **An idea?** [Describe it](../../issues/new?template=module.yml), no code needed.
* **A finished one?** See [CONTRIBUTING.md](CONTRIBUTING.md). A module can be tried first on your own device: panel → Modules → Your own module.

## Sources and licences

The code is under the [MIT licence](LICENSE). The data belongs to its sources:

* electricity prices: Bundesnetzagentur | SMARD.de through [Energy-Charts](https://energy-charts.info/), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); averaged by the hour and converted to the local currency;
* exchange rates: European Central Bank, through [Frankfurter](https://frankfurter.dev/);
* Kp index forecast: [NOAA SWPC](https://www.swpc.noaa.gov/), public domain;
* public holidays: [Nager.Date](https://date.nager.at/), MIT;
* Polish name days: npm package [imieniny](https://www.npmjs.com/package/imieniny), MIT.

The device or the user's own script asks these directly: [Open-Meteo](https://open-meteo.com/) and CAMS (CC BY 4.0), IMGW-PIB (processed data),
Deutscher Wetterdienst through [Bright Sky](https://brightsky.dev/) (CC BY 4.0), the US National Weather Service, USGS, and GBFS feeds of bike operators.

This project is not connected with GeekMagic or with the authors of the data.
