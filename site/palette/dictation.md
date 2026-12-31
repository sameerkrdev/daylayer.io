---
description: Speak, and Daylayer types it. Your voice stays on your computer.
icon: microphone
---

# Dictation

Press **Ctrl+Alt+M** and speak. Press it again, and the text appears in the app you were in.

## Set it up

1. Open **Settings**, choose **Dictation** and turn it on.
2. Install Whisper (or `tinyasr`, for the TinyASR models), which writes down what you say. If it is missing, the page shows the command to copy. Daylayer never installs anything itself.
3. Under **Speech model**, press **Download** next to one. The button shows the size.
4. To have the text typed into your apps, turn on the [GNOME extension](../get-started/gnome-extension.md). Without it the text comes up in the palette, and **Enter** copies it.

| Model | Good for |
|---|---|
| tiny | Slow computers; the most mistakes |
| base | Clear speech; a good start |
| small | Fewer mistakes, slower |
| medium | Better still, and slow without a fast computer |
| turbo | Nearly the best, and faster than the other large ones |
| large | The fewest mistakes, and the slowest |
| TinyASR | Small and quick, by Telegram. One model for each few languages; it does not use your own words |

You can change the model at any time. **Show all models** also has **Your own Whisper model**, for any other model file made for whisper.cpp. The TinyASR models were not tested with the real `tinyasr` program yet.

## While you speak

A small pill at the foot of the screen shows how loud you are. With the GNOME extension your words appear underlined in the text box where you write, a second or more behind you. They may still change until you finish. Apps that cannot show them, and Daylayer without the extension, have your last words in the pill instead. With the [GNOME extension](../get-started/gnome-extension.md), **Enter** finishes, and **Esc** cancels and forgets what you said, in whatever app you are. Daylayer takes these two keys only while it listens; choose **Ctrl** with them, or none, in the settings. The buttons for both show when you point at the pill. It stops by itself after 20 minutes.

Stay in the app until the text is there. If you switch to another one, the text comes up in the palette instead.

## Make it fit

| Setting | What it does |
|---|---|
| **Microphones** | Yours in order, such as a headset first. The first one that is connected is used |
| **Language** | Choosing yours is faster than **Any** |
| **Your own words** | Names and terms, spelled your way |
| **Tidy it up** | Leaves out "um" and "uh", and puts spaces and capitals right. With **Any** as the language "um" stays, because it is a word in German |
| **Music and videos** | While it listens they pause, get quieter, or go on |
| **Show the words while you speak** | In the text box, or in the pill. Needs `whisper-cli` or `tinyasr`, and uses more of the processor and battery. Larger models are further behind |
| **Sounds** | A soft one when it begins to listen, and one when it stops. Off at first |
| **Keep a history** | The last 200 texts, under **Past dictations**, by day and with a preview, where **Enter** types one again; and how many words a minute you speak. Off at first |

**Try it** on the same page has a field to practise in.

In the palette, **Dictate a note** adds a line to your notes instead, **Dictate a question to ...** asks the AI, and **Add a word to dictation** adds one of your own words.

## Let an AI rewrite it

Off at first. It needs [AI answers](ai.md). **Light** corrects grammar and slips. **Strong** also shortens and orders what you said. The settings say where the text goes: it can stay on your computer with Ollama.

You can add your own instructions, and a style for an app that you choose from a list, such as "short and friendly" for Slack. For that the GNOME extension has to be on. If the model fails or takes longer than 45 seconds, you get the text as you said it.

## Your privacy

Your voice never leaves your computer. The recording is deleted as soon as it is written down. The only download is the speech model. Only if you turn on rewriting with AI, the written text, your own words and your instructions go to the model you chose.

## Not possible

You cannot hold a key to talk or press one twice. Daylayer would have to watch your keyboard for that, and it does not.

{% hint style="warning" %}

New, and tested only with a synthetic voice, not a real microphone. Check the text before you send it.

{% endhint %}
