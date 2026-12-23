# Ready-made custom cards from open data

**English** · [Polski](CARDS-PL.md)

[examples/karty.gs](../examples/karty.gs) contains 8 cards. They need no keys and no accounts other than the Google
account already connected for the calendar ([CALENDAR.md](CALENDAR.md)). The card texts are in Polish and most of the sources cover Poland.

![Cards: power price, warning, windscreen, laundry, shops, aurora, bikes, pollen](img/karty.png)

| Name | What it shows | When it is hidden | Source |
|---|---|---|---|
| `prad` | Polish market power price (RCE) this hour, chart of the day, cheapest 2 hours | – | PSE S.A. |
| `ostrzezenia` | weather warning for your county | no warnings | IMGW-PIB |
| `szyby` | whether the car windscreen will need scraping in the morning | morning above 5 °C | DWD via Bright Sky, CC BY 4.0 |
| `pranie` | the hours when laundry will dry outside (from 17:00: tomorrow) | – | DWD via Bright Sky, CC BY 4.0 |
| `sklepy` | whether shops in Poland open next Sunday, and the next public holiday | – | computed from the law, no network |
| `zorza` | chance of aurora within 24 hours | Kp below 5 | NOAA SWPC, public domain |
| `rower` | bikes available at the nearest Nextbike station | no station within 5 km, winter break | nextbike GBFS, CC0 |
| `pylki` | the strongest pollen | out of season | Open-Meteo, CC BY 4.0, non-commercial only |

## Installation

1. Open your calendar project at [script.google.com](https://script.google.com).
2. **Files + → Script**, name it `Karty`. Paste the whole `karty.gs`. If you already have your own `karty()` function, remove it: there can be only one.
3. At the top of the file set the cards you want (6 at most), your coordinates and the county code: the first 4 digits of TERYT ([GUS search](https://eteryt.stat.gov.pl)).
4. Select the **autoryzuj** function, click **Run** and allow the connection to an external service. The log shows the finished cards.
5. **Deploy → Manage deployments → Edit → Version: New version → Deploy**.
6. In the device panel: **Custom cards → Fetch cards from the Google script**, refresh every 15 min.

## Good to know

* `prad` is the wholesale price without fees and taxes. It matters for dynamic tariffs and solar owners, not for a flat tariff.
* `szyby` and `pranie` are simple rules computed from the forecast (temperature, humidity, precipitation, clouds), not a guarantee.
* `ostrzezenia` refreshes every dozen minutes or so. It does not replace official emergency alerts.
* `pylki`: the free Open-Meteo limit is counted per IP address and Google's server addresses are shared, so this card may disappear at times.
* When a service does not respond, the previous card stays for a while and then disappears. The others keep working.
* `rower`: Nextbike systems and their names (`nextbike_…`) are in the [GBFS list](https://github.com/MobilityData/gbfs/blob/master/systems.csv).

Attribution required by IMGW-PIB: „Źródłem pochodzenia danych jest Instytut Meteorologii i Gospodarki Wodnej – Państwowy
Instytut Badawczy. Dane Instytutu Meteorologii i Gospodarki Wodnej – Państwowego Instytutu Badawczego zostały przetworzone.”
DWD and Open-Meteo data are processed as well. The IMGW-PIB terms allow free private use.
