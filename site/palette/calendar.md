---
description: Your schedule and your next call, from the keyboard.
icon: calendar
---

# Calendar

Turn it on in Daylayer's settings, under **Calendar**. It shows the calendars that GNOME already has. Add an online account in GNOME Settings, **Online Accounts**. You can also add `.ics` files; Daylayer only reads them.

| Search for | What you get |
|---|---|
| **My schedule** | The next meeting, then the next 60 days. Type a title, a place or a person |
| **New event** | Type `Lunch with Sam tomorrow 13:00` or `Review friday 15:00-15:30` |
| **Copy my free times** | Your free hours of the next five weekdays, 9:00 to 18:00, to paste in a message |

## Join a call

Shortly before a meeting starts, it is at the top of the empty palette. Press Enter to join. In **My schedule**, Enter joins from an hour before the start; for a later meeting it shows the details.

Ctrl+K on a meeting copies the link or the details, opens your calendar app, or starts an email to everyone invited.

Daylayer finds links of Google Meet, Zoom, Teams, Webex, Jitsi, Whereby and others. It never joins by itself.

## Make an event

Add a place, guests and notes after semicolons, in any order:

```text
Lunch tomorrow 13:00; Cafe Roma; sam@example.com; notes: bring the plan
```

If you add guests, your calendar's server may send them an invitation once the event is in it.

**New event** opens your calendar app, which asks before it keeps the event. Without one, or with Ctrl+K, Daylayer adds it to a calendar itself after you confirm.

**Ctrl+E** in **New event** opens a form for all of it instead.

| Keys in **My schedule** | What they do |
|---|---|
| Ctrl+Enter | Join a call that is more than an hour away |
| Ctrl+. | Show the details |
| Ctrl+Shift+E | Email everyone invited |

## Settings

* The calendars and files to read.
* How long before and after the start a meeting is on top of the palette.
* A notification with a **Join** button before each meeting. It is off at first.
* **Next meeting in GNOME's top bar**, such as `Stand-up in 12 min`. A click opens **My schedule**. It is off at first, and its title can be hidden. It needs the [GNOME extension](../get-started/gnome-extension.md).
* Only meetings with a call, and whether whole-day events are listed.

{% hint style="info" %}
Not tested yet with an online account or GNOME Calendar. You cannot accept or decline invitations in Daylayer; use your calendar app.
{% endhint %}
