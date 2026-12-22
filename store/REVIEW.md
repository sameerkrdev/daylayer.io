# Review checklist

Read all of the code. A machine checked the form; only a person sees what it does.

## Does it say what it does

- [ ] The code does what the description says, and nothing else.
- [ ] Every host it contacts is in `permissions.hosts`. Daylayer cannot enforce this, so it depends on you.
- [ ] Every program it starts is in `permissions.programs`. This is not enforced either.
- [ ] The folders are as narrow as they can be, and `write` is there only when it writes.

## Is it safe

- [ ] No text from the user, a file or the network is put into a shell command.
- [ ] Passwords come from preferences of the type `password`. They are not printed, saved or sent to another host.
- [ ] No code is downloaded, unpacked or built from text at run time.
- [ ] Nothing is minified, encoded or hidden. Libraries that it brings along are unchanged copies; compare them with their source.
- [ ] Compare an update with the version before it, line by line, also in files that look unimportant.

## Is it allowed

- [ ] The licence fits GPL-3.0-or-later, also for what it brings along.
- [ ] The name and the pictures do not make it look official.
- [ ] No usage data, no advertising.
- [ ] If the author is not an owner, an owner approved.

## Does it work

- [ ] `daylayer extension check` finds nothing.
- [ ] It says something useful without the network, a program or an account.
- [ ] Every command works with the keyboard alone.
