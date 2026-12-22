import daylayer


@daylayer.command("hello")
def hello(event):
    who = event.arguments.get("who") or "world"
    text = f"{event.preferences['greeting']}, {who}!"
    return daylayer.list(
        [
            daylayer.item(
                text,
                subtitle="Enter copies it",
                icon="👋",
                actions=[daylayer.copy("Copy", text)],
            )
        ]
    )


daylayer.start()
