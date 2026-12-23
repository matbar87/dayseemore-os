# How to add a module

*[Po polsku](CONTRIBUTING-PL.md)*

## 1. Is the data allowed?

Only data that **anyone may use without asking for consent**: an open licence (CC0, CC BY, public domain) or terms that plainly allow it.
No keys, no accounts, no reading of ordinary web pages. When the terms are not clear, the module is not accepted. Name the source the way its licence asks for it.

## 2. Choose the kind

* **Recipe** – best for a start: one JSON file, no code. The device asks the source over `http` (Open-Meteo or a device at home) or `https` and calculates the card with short expressions.
* **Ready data** (`feeds/<name>.js`) – when the answer is long, the same for everyone, or the server does not work with the device.
* **Google** (`google.gs`) – when the card needs the user's calendar, mail or sheets.

The format, all fields and expressions: [docs/MODULES.md](https://github.com/matbar87/dayseemore-os/blob/main/docs/MODULES.md).

## 3. Try it on your device

Panel → **Modules** → **Your own module**: paste the contents of your file from `modules/` and choose **Save and show**. You see the card or an error at once.

## 4. Files

1. `modules/<id>.json` – start with a copy of a similar module. `id`: 2 to 15 characters `a-z 0-9 -`. When you change something later, raise `v`: devices then offer an update.
2. `test/cases/<id>.json` – a time, a sample answer of the source and the expected card. The first case needs both languages; add one for "nothing to show" (`null`).
3. Tests (Node 22, g++ and a copy of dayseemore-os with ArduinoJson, see [`check.yml`](.github/workflows/check.yml)):

```
export DAYSEEMORE=../dayseemore-os
node test/recipes.js       # definitions and recipes
node test/feeds.js         # ready data
node test/google.js        # Google cards
```

You can also just open a pull request: GitHub runs the tests and shows the result, with a picture of the card in **previews**.

## 5. Pull request

One module per request. The owner checks the source, its licence and the texts, and approves by hand; nothing gets into the catalogue by itself.
Code that runs in the user's Google account or in this repository's workflow is read line by line, so keep it short.

A good card: one big value, a title of up to 20 characters, one line of text, and it is hidden when there is nothing to say.
