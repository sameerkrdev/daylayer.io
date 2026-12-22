---
description: Build Daylayer from source and start it.
icon: download
---

# Install Daylayer

There are no packages yet. Building takes a few minutes.

{% hint style="info" %}

You need Qt 6.10 or newer. Ubuntu 26.04 has it; Ubuntu 24.04 does not.

{% endhint %}

{% stepper %}

{% step %}

## Install the build tools

On Ubuntu 26.04:

```sh
sudo apt install git cmake ninja-build g++ pkg-config \
  qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools \
  qml6-module-qtquick qml6-module-qtquick-window \
  qml6-module-qtqml-workerscript qml6-module-qtcore \
  libkf6syntaxhighlighting-dev libssl-dev libpipewire-0.3-dev \
  libavcodec-dev libavformat-dev libavutil-dev libswscale-dev
```

{% endstep %}

{% step %}

## Get the source and build it

```sh
git clone https://github.com/sameerkrdev/daylayer.io.git
cd daylayer.io
cmake --preset release
cmake --build --preset release
```

{% endstep %}

{% step %}

## Install it for your user

```sh
cmake --install build/release --prefix ~/.local
```

This needs no administrator rights. If your terminal does not find `daylayer` afterwards, log out and in once.

{% endstep %}

{% step %}

## Start it

Open **Daylayer** from your apps. The first time, GNOME asks you to allow its shortcuts.

{% endstep %}

{% endstepper %}

## Update

Run `git pull`, then build and install again. Quit Daylayer with its palette command **Quit Daylayer** and start it again.

## Remove

Quit Daylayer, then delete what was installed:

```sh
rm ~/.local/bin/daylayer ~/.local/share/applications/io.daylayer.Daylayer.desktop
rm -r ~/.local/libexec/daylayer
rm -r ~/.local/share/gnome-shell/extensions/companion@daylayer.io
```

Your settings are in `~/.config/daylayer`. Your snippets, links, sites and scripts are in `~/.local/share/daylayer`.
