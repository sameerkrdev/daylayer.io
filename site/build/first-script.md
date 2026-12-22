---
description: From an empty file to a working command in two minutes.
icon: rocket
---

# Create your first script

The short way: search for **New script** in the palette, type a name, and choose Shell or Python. Daylayer makes a runnable script with every header line and opens it. The steps below do the same by hand.

{% stepper %}

{% step %}

## Open the scripts folder

In the palette, search for **Open the scripts folder**. It is `~/.local/share/daylayer/scripts`.

{% endstep %}

{% step %}

## Save this file there as hello.sh

```sh
#!/bin/sh
# @daylayer.title Say hello
# @daylayer.description Greets someone
# @daylayer.icon 👋
# @daylayer.packageName Demo
# @daylayer.argument1 { "type": "text", "placeholder": "Their name" }
echo "Hello, $1!"
```

{% endstep %}

{% step %}

## Make it runnable

```sh
chmod +x ~/.local/share/daylayer/scripts/hello.sh
```

{% endstep %}

{% step %}

## Run it

Open the palette, type `hello` and press **Enter**. Daylayer asks for the name.

<figure><img src="../.gitbook/assets/script-argument.png" alt="The palette asks for a name; 'Ada' is typed"><figcaption></figcaption></figure>

Press **Enter** again to see the result.

<figure><img src="../.gitbook/assets/script-result.png" alt="The palette shows 'Hello, Ada!'"><figcaption><p>Enter copies it. Esc closes.</p></figcaption></figure>

{% endstep %}

{% endstepper %}

## Next

* All the header lines: [script reference](script-reference.md)
* More ideas: [example scripts](examples.md)
* Give it keys: [shortcuts](../get-started/shortcuts.md)
