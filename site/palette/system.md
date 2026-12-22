---
description: Sound, Wi-Fi, Bluetooth, power and more.
icon: sliders
---

# System and devices

## Commands

Lock, sleep, hibernate, restart, shut down, log out, volume up or down, set the volume to 0, 25, 50, 75 or 100 % (or **Set the volume...** to type a number), mute the sound or the microphone, dark mode, night light, Wi-Fi, Bluetooth and airplane mode on or off, camera off or on, power mode, show or hide hidden files in Files, open or empty the trash. The ones you cannot take back ask first.

Turning off the camera uses GNOME's privacy switch: apps that ask for the camera through the desktop are refused, apps that open the device themselves are not.

With the [GNOME extension](../get-started/gnome-extension.md): **Show the desktop**, **Dismiss all notifications**, **Quit all apps** and **Quit all other apps** (both ask first).

## Apps

Ctrl+K on an app: quit, force quit, restart or hide it (with the GNOME extension), copy its name or path, show its file, uninstall it. **Find leftover files...** lists its folders in `~/.config`, `~/.cache`, `~/.local/share`, `~/.local/state` and `~/.var/app` whose name is the app's own; move one or all to the trash, after you confirm.

## Focus time

See [Timers, focus, to-do and notes](time.md#focus-time).

## Quit unused apps

List apps in the Apps settings, or use Ctrl+K on an app, **Quit by itself when unused**. Daylayer asks them to close after three minutes without the keyboard, or the time you set: `Slack = 10`. This is the same as their close button, so an app with unsaved work asks you.

An app is left alone while it plays or records sound, while it has a dialog open, or while its title marks unsaved work. It needs the GNOME extension and the program `pw-dump`, which comes with PipeWire. Without them nothing is quit.

## Caps Lock as the Hyper key

A switch in the settings, Shortcuts, turns Caps Lock into Hyper: an extra key for shortcuts such as Hyper+E, which no app uses. It changes GNOME's own keyboard option (`caps:hyper`). Turn it off, or run **Give Caps Lock its job back**, to put back what was there. Keys with Hyper need the GNOME extension.

## Dark mode by itself

In the System commands settings, choose when dark mode begins and ends, or **With the sun**. For the sun, type a city such as `Berlin`, or a place such as `52.5, 13.4`. Daylayer works out sunrise and sunset itself and asks no location service. Daylayer must be running. If you change the style yourself in between, that stays until the next change.

## Fullscreen apps

**Rest the keys in fullscreen apps**, in the same settings, gives Daylayer's keys to a game or film while it fills the screen. It needs the GNOME extension.

## My year with Daylayer

Turn on counting in the same settings. **My year with Daylayer** then shows what you used most and for how long you focused, and copies it as text or as a picture. Only counts are kept, in one file on your computer that only you can read. **Clear** deletes it.

## Lists

| Search for | To |
|---|---|
| **Wi-Fi networks** | Join or leave a network |
| **Eject drives** | Eject one removable drive, or all |
| **Bluetooth devices** | Connect or disconnect |
| **Sound devices** | Choose the speaker and microphone |
| **Volume of apps** | Make one app louder, quieter or mute |
| **Games** | Play games from Steam, Lutris, Heroic and Bottles, and other installed games. Lutris needs the `sqlite3` program |
| **Now playing** | Play, pause and skip |
| **Running programs** | Find and stop a program |
| **About this computer** | See memory, disk, battery and address |
| **Keep the computer awake** | Stop it from sleeping for a while |
| **Pick a colour from the screen** | Copy a colour's code |

{% hint style="info" %}

Listing is tested. Connecting, switching and stopping are not tested yet, nor anything added on 2026-12-22.

{% endhint %}
