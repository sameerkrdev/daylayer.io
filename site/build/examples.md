---
description: Four small scripts to copy.
icon: lightbulb
---

# Example scripts

## Show something

{% code title="disk-space.sh" %}

```sh
#!/bin/sh
# @daylayer.title Free disk space
# @daylayer.description How full the home drive is
# @daylayer.icon 💾
# @daylayer.packageName Examples
df -h "$HOME"
```

{% endcode %}

## Ask for something

{% code title="branch-name.py" %}

```python
#!/usr/bin/env python3
# @daylayer.title Branch name from a title
# @daylayer.description "Fix login page" becomes fix-login-page
# @daylayer.icon 🌿
# @daylayer.packageName Examples
# @daylayer.argument1 { "type": "text", "placeholder": "The title of the issue" }
import re
import sys

print(re.sub(r"[^a-z0-9]+", "-", sys.argv[1].lower()).strip("-"))
```

{% endcode %}

## Do something quietly

{% code title="larger-text.sh" %}

```sh
#!/bin/sh
# @daylayer.title Larger text
# @daylayer.icon 🔎
# @daylayer.mode silent
gsettings set org.gnome.desktop.interface text-scaling-factor 1.25
```

{% endcode %}

## Ask before doing something

{% code title="clear-thumbnails.sh" %}

```sh
#!/bin/sh
# @daylayer.title Delete saved thumbnails
# @daylayer.icon 🧹
# @daylayer.needsConfirmation true
rm -rf "$HOME/.cache/thumbnails"
echo "Deleted."
```

{% endcode %}
