---
description: See what your computer is doing, and what makes it slow.
icon: chart-line
---

# Monitor

The monitor shows how busy your computer is, and which program keeps it busy. Turn it on in **Settings → Monitor**.

## Open it

Type `resource monitor` in the palette, or press **Open** in its settings. You can give it a shortcut.

| Page | What it shows |
|---|---|
| Overview | The most important numbers, with graphs |
| Processor | Each core, its speed, the load and the temperature |
| Memory | What is in use, and what was moved to the disk |
| Graphics | What the driver of your card tells |
| Disks | Free space, and what is read and written |
| Network | Each connection |
| Battery and sensors | Charge, health and temperatures |
| Processes | Every program that runs |

**Ctrl+1** to **Ctrl+8** change the page. The graphs show the last minute, 5 minutes or hour.

## Find what makes the computer slow

1. Open **Processes**.
2. Click **Processor** at the top of the list. The busiest program is first.
3. Choose **By app** to see all parts of an app as one.
4. Click a program to see more about it.

To end it, press **End…** and answer the question. If it does not react, use **Force to end…**. What is not saved in it is then lost. You can only end programs of your own.

| Key | What it does |
|---|---|
| **Up**, **Down** | Choose a program |
| **Delete** | End it, after a question |
| **Shift+Delete** | Force it to end, after a question |

## Numbers in the top bar

Settings can put the processor, memory, temperature and network in GNOME's top bar, each behind its icon. This needs the [GNOME extension](../get-started/gnome-extension.md). A click on them opens the monitor.

## Be told when it is too much

Set a limit in the settings, such as 90 % for the processor. You get a notification when it stays above that for a minute.

{% hint style="info" %}

The monitor reads nothing while its window is closed, unless you turned on a number in the top bar, a limit or the Resources widget. So the graphs have gaps.

{% endhint %}

{% hint style="warning" %}

Not tested in daily use yet. Intel graphics cards do not tell how busy they are without administrator rights.

{% endhint %}
