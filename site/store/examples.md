---
description: Two complete extensions to read and copy from.
icon: shapes
---

# Example extensions

Both are in [`sdk/examples`](https://github.com/sameerkrdev/daylayer.io/tree/main/sdk/examples) and work without the network. Load the folder of one to try it.

| Extension | Shows how to |
|---|---|
| **Branch name** (Node) | answer while the user types, use a preference, copy text |
| **Reading list** (Python) | keep data in a file, check a form, open links, ask before removing, show a text page and a card |

## A form that is checked

```python
@daylayer.form()
def on_form(event):
    link = event.values["link"].strip()
    if not link.startswith("https://"):
        return form(event.values, {"link": "Start it with https://"})
    save(link)
    return daylayer.close("Added")
```

Return the form again with `problems`, and Daylayer shows each one under its field. What the user typed stays.

## A list that follows the typing

```js
daylayer.query((event) => page(event.text));
```

With `asks: true` a list sends you what is typed, after a short pause. Without it, Daylayer filters the rows for you.
