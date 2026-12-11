---
description: What protects you, and what does not.
icon: shield-halved
---

# Extension security

{% hint style="warning" %}

**Planned.** This describes the goal.

{% endhint %}

| Danger | What helps |
|---|---|
| An extension does something it does not say | Its source is public and a person reads it before it is published |
| The download is not the code that was read | Our checks build it from that code. Daylayer compares its SHA-256 with a signed list |
| An owner's account is stolen | Every update is a pull request that is read again |
| A bad one gets through | Maintainers withdraw it, and Daylayer turns it off |
| It crashes or hangs | It is a separate program. Daylayer goes on and can stop it |

## What we do not claim

**An extension runs with your rights.** At first, permissions are shown and reviewed but not enforced. A sandbox comes later, after it has been tested. Until then, install only what you trust, as with any program.

## Report a problem

Report a harmful extension or a security hole [privately](https://github.com/sameerkrdev/daylayer.io/security/advisories/new), not in a public issue.
