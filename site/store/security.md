---
description: What protects you, and what does not.
icon: shield-halved
---

# Extension security

{% hint style="warning" %}

The store is not open yet, and none of this was tested by hand.

{% endhint %}

## The sandbox

With the optional program bubblewrap (`bwrap`), an extension runs in a box:

| It can | It cannot |
|---|---|
| Read the system's programs and its own folder | See your home folder, apart from the folders on its page |
| Write to a data folder of its own | See your other programs, windows or passwords |
| Copy, open links and notify through Daylayer, if its page says so | Read your clipboard, or copy without you |

## What the box does not do

* **It does not limit websites.** An extension without a network permission has no network at all. One that names a website can reach every address, and services on your computer.
* **It does not limit programs.** The list on its page is what the author says. They run inside the same box.
* **It does not limit memory or processor time.**

## Without bubblewrap

Extensions do not start. You can let one run with your rights, on its card in Settings. **Its program can then do everything that you can**: read and delete your files and send them anywhere. Daylayer asks again for its next version.

## The store

| Danger | What helps |
|---|---|
| An extension does something it does not say | Its source is public and a person reads it before it is published |
| The download is not the code that was read | The list is signed, and it has the SHA-256 of each package. Both are checked before anything is unpacked |
| Someone shows you an old list | Daylayer refuses a list that is older than the last one |
| An owner's account is stolen | Every update is a pull request that is read again |
| A bad one gets through | Maintainers withdraw it. Daylayer turns it off the next time you open the store |

People who review make mistakes. Install only what you need.

## Report a problem

Report a harmful extension or a security hole [privately](https://github.com/sameerkrdev/daylayer.io/security/advisories/new), not in a public issue.
