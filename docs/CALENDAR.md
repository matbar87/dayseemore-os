# Calendar, Gmail and Google Tasks in Dayseemore OS – guide

**English** · [Polski](CALENDAR-PL.md)

The **Calendar** screen shows the current or next event today and a few more after it,
from the calendars you choose. It connects to Google through a small **Google Apps Script** that
you run on **your own** Google account (free, no server, the device never gets your account password).

```
SmallTV ──HTTPS + token──▶ your Apps Script (script.google.com) ──▶ Google Calendar
          ◀── only today's events (title, times, color) ──
```

## Why a script and not "Sign in with Google"?

Sign-in for devices without a keyboard (the OAuth "device flow") **does not allow** access to Calendar.
An Apps Script runs as you, has access to your calendars, and gives the device only what its code
returns: today's events. The code is short – you can read it (`web/calendar_apps_script.gs`).

## What the script does

| Request (from the device/panel) | What it does |
|---|---|
| `…/exec?token=…&from=…&to=…` | returns events in the day range that have not ended yet (max 8; declined invitations left out) |
| `…/exec?token=…&list=1` | list of your calendars (name, color, selected or not) – for choosing in the panel |
| `…/exec?token=…&select=id1,id2` | remembers the selected calendars (in the script properties) |
| `…&ev=0` | no events – when the device refreshes only mail or tasks (each has its own interval) |
| `…&mail=1` (Gmail enabled) | adds the number of unread messages from today (up to 100) and in the whole Inbox, plus sender and subject of the 3 newest from today |
| `…&tasks=1` (tasks enabled) | adds Google Tasks: for today, overdue (max 5 titles), number of open tasks and the nearest due date |
| `…&cards=1` (custom cards enabled) | adds the result of your `cards()` function from a separate project file – see [INTEGRATIONS.md](INTEGRATIONS.md#custom-cards) |
| `…&st=id~settings` (Google cards from the Store) | adds one card for each installed module; the device also sends its language (`pl=1`) and approximate location (`at=52.23,21.01`) – see [MODULES.md](MODULES.md) |

The panel puts into the script only the parts the installed modules need – without Gmail or tasks Google does
not ask for access to them.

**Tasks (Google Tasks)** need an advanced service: in the Apps Script editor, on the left,
**Services +** → **Google Tasks API** → **Add**. Then run the `authorize` function and deploy a new version (below).
A Google Tasks due date is a day only, so "today" and "overdue" follow the script project's time zone
(Project Settings → Time zone).

Without the correct token the script only answers `{"error":"wrong token"}`.

## Step by step

1. **Open the device panel** → **Settings** → the **Google account** card. The panel has already generated a
   **token** – keep it or click "Generate new". If you want Gmail, tasks or Google cards from the Store,
   install them first in **Modules** – the script contains only what the installed modules need.
2. Click **Copy script** (the token is already in it).
3. Go to **https://script.new** (or script.google.com → *New project*) and sign in with the account whose
   calendar you want to show. Name the project, e.g. "SmallTV calendar".
4. Delete the sample `myFunction` and **paste the script**. Save (Ctrl+S / the disk icon).
   With tasks enabled: **Services +** → **Google Tasks API** → **Add**.
   Then at the top choose the function **authorize** → **Run** and allow access (see step 6).
5. **Deploy → New deployment** → next to "Select type" click the gear → **Web app**:
   * Description: anything,
   * **Execute as: Me** (your account – this is how the script sees your calendars),
   * **Who has access: Anyone** (the device does not sign in to Google; the token protects it),
   * **Deploy**.
6. Google asks you to **authorise access to the calendar**. You will see the warning "Google hasn't verified
   this app" – that is normal for your own scripts: *Advanced → Go to SmallTV calendar (unsafe) → Allow*.
   The script asks only for the enabled services.
7. Copy the **Web app URL** – it looks like this:
   `https://script.google.com/macros/s/AKfycb…long-id…/exec`
   (important: it ends with **/exec**, not /dev).
8. In the panel paste it into the **Web app URL** field and click **Save and connect**.
9. **Calendar** tab → **Calendars** card → **Load calendar list** → tick the ones you want → **Save selection**.
   Without a selection the primary calendar is used.
10. **Screens** tab: add "Calendar" to the rotation or switch to it right away.

Check in a browser (put your token instead of `TOKEN`):
`https://script.google.com/macros/s/…/exec?token=TOKEN&list=1` – you should see the list of calendars as JSON.

## Changes and upkeep

* **Changing the code or the token, installing Gmail, tasks or a Google card with a new service**: paste the new version, save, run the
  **authorize** function (this is the only way Google asks for new permissions – deploying a new version
  does not, and the script then fails with "You do not have permission to call…"), then **Deploy → Manage
  deployments → pencil → Version: New version → Deploy**. The `/exec` address stays the same. (Saving the code
  alone does not change the running deployment!) No need to create a new project.
* **Refresh**: calendar, Gmail and tasks have separate intervals (Calendar, Gmail and Tasks tabs);
  when several are due at once, the device fetches them in one request.
* **Cutting off access**: Deploy → Manage deployments → Archive, or delete the project. You can also
  revoke the permissions at https://myaccount.google.com/permissions.
* **Google quotas** (personal account): tens of thousands of calls a day – refreshing every 10 minutes
  is about 150 calls a day.
* **Time zone**: the device sends the bounds of its day (`from`/`to`), so "today" follows the time zone
  set in the panel (Clock tab), whatever the Apps Script project's time zone is.

## Privacy and security

* Anyone who knows the **/exec address and the token** can read today's events from the selected calendars
  (title, times, color). Nothing more – the script writes nothing to the calendar and does not return
  descriptions, places or guests. From Gmail – only counts, sender and subject, never the message body.
  Treat the token like a password.
* "Who has access: Anyone" gives nobody access to your account: without the token the script only answers
  "wrong token", and only you can change its code. For Gmail, Google requires a broad mail permission
  (Apps Script has no narrower one), but the script only reads – it sends, changes and deletes nothing.
* The token is stored on the device and visible in the panel – if others at home should not know it,
  set a **panel password** (Settings → Panel password).
* The device connects over HTTPS and **checks Google's certificate** (Google Trust Services: GTS Root R1/R4,
  valid until 2036). If Google changed its certificate authority, the calendar would show a TLS error –
  a firmware update would fix it.

## When something does not work

| Message | What to do |
|---|---|
| `script: wrong token` | token in the panel ≠ token in the script; paste the script again and deploy a **new version** |
| `HTTP 401/403` | the deployment's access is not "Anyone", or it was not authorised |
| `You do not have permission to call…` | the script uses a new service without consent: run **authorize** in the editor, then deploy a new version |
| `update the script` | Gmail, tasks or custom cards were enabled but an older script is deployed – copy, paste, authorise, deploy |
| `response is not JSON` | the address does not end with `/exec`, or the deployment was archived |
| `… / TLS: …` | problem with the encrypted connection (device time? certificate?) – check the clock in the panel |
| `not enough memory` | temporary lack of RAM (encryption needs ~25 KB); the device retries in 2 minutes |
| `no time sync` | the device has no time from the internet yet – the certificate cannot be checked without it |
