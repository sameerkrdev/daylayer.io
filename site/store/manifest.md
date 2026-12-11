---
description: The file that describes an extension.
icon: file-lines
---

# Manifest (draft)

{% hint style="warning" %}

**Draft.** Nothing reads this file yet, and it will change.

{% endhint %}

{% code title="daylayer.json" %}

```json
{
  "id": "npm-search",
  "name": "npm Search",
  "description": "Search npm packages and copy the command that installs one.",
  "version": "1.0.0",
  "api": 1,
  "license": "MIT",
  "owners": ["your-github-name"],
  "categories": ["Developer tools"],
  "run": ["python3", "src/main.py"],
  "commands": [
    {
      "id": "search",
      "title": "Search npm packages",
      "keywords": ["node", "javascript"]
    }
  ],
  "permissions": {
    "network": ["registry.npmjs.org"],
    "run": [],
    "files": [],
    "clipboard": false,
    "notifications": false
  }
}
```

{% endcode %}

| Field | Meaning |
|---|---|
| `id` | Small letters, digits and hyphens. Never changes |
| `api` | The version of the [protocol](protocol.md) |
| `owners` | GitHub names that approve changes |
| `run` | The program and its arguments. Never a shell line |
| `commands` | What appears in the palette. Read from here, so the program starts only when it is used |
| `permissions` | Everything that it uses outside itself |
