---
description: From your folder to everyone's palette.
icon: upload
---

# Publish an extension

{% hint style="warning" %}

**Planned.** You cannot publish yet. This page shows how it is meant to work.

{% endhint %}

{% stepper %}

{% step %}

## Prepare your folder

```text
extensions/branch-name/
├── daylayer.json     the manifest
├── README.md         what it does and how to set it up
├── CHANGELOG.md      what changed in each version
├── icon.png          512 × 512
├── screenshots/      up to six
└── src/              your code
```

See the [manifest](manifest.md) and the [store rules](rules.md).

{% endstep %}

{% step %}

## Open a pull request

Fork the extensions repository, add your folder and open a pull request. One extension per pull request.

{% endstep %}

{% step %}

## Pass the checks

Machines check the manifest, the license, the pictures and the size, and build it.

{% endstep %}

{% step %}

## Answer the review

A maintainer [reads the code](review.md) and may ask for changes.

{% endstep %}

{% step %}

## It is in the store

After the merge it is built, signed and listed automatically.

{% endstep %}

{% endstepper %}

## Improve someone else's

Change its folder and open a pull request. One of its owners is asked to approve.

## Take one down

Owners can ask to remove theirs. Maintainers can withdraw one that is harmful; Daylayer then turns it off and says why.
