---
description: Change the colours, or make your own theme.
icon: palette
---

# Themes

Open **Settings**, **General**. Under **Appearance**, choose one theme for the light look and one for the dark look, and whether Daylayer follows the system. **Open theme studio** has more themes and makes your own. The first one in each row, **Daylayer**, is the usual look.

In the palette, **Switch theme** lists the same themes. Enter uses one and leaves the list open, so you can try the next.

The theme studio lists all themes that came with Daylayer beside your own. Nothing is downloaded.

A theme can bring its own accent colour. It then takes the place of the one in **General**.

## Make your own

1. Press the copy button on a theme.
2. Give it a name and choose the colours, solid or from one to another. The picture shows them at once, and **Ctrl+Z** takes a change back.
3. Press **Save**.

Colours are written as `#RRGGBB`. Below the picture you see which text is hard to read: text needs a contrast of 4.5 to 1 or more with what is behind it.

## Share a theme

Under each theme, one button copies it as JSON and one saves it as a file in Downloads. To add one, choose a file or press **Paste…** at the end of the page.

```json
{
    "daylayerTheme": 1,
    "name": "Dusk",
    "appearance": "dark",
    "colors": {
        "canvas": "#101418",
        "text": "#F2F4F6",
        "accent": "#8FC7E8"
    }
}
```

A colour that is missing stays as in the usual look. The names are `canvas`, `side`, `surface`, `elevated`, `selected`, `fill`, `chip`, `text`, `muted`, `border`, `error`, `accent`, `accentFill`, `onAccent` and `surfaceEnd`. With `surfaceEnd` the palette goes from the colour `surface` at its top to this one at its foot. Daylayer refuses a file with anything else in it.
