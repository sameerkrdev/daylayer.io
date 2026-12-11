# Public documentation site

The user's and developer's guide is in [`site/`](../site/README.md) and is meant for [GitBook](https://gitbook.com/docs/getting-started/git-sync). This `doc/` folder stays the internal documentation. Status 2026-12-11: written, **not published**; how it looks on GitBook is not checked.

- `.gitbook.yaml` at the root points GitBook to `site/`. `site/SUMMARY.md` is the menu; a page that is not in it does not show.
- Pictures are in `site/.gitbook/assets/`.
- Write plain, short sentences for people who do not know the project. Mark what is not tested or only planned.
- A user-visible change updates its page in the same pull request.

## Publish it the first time

Only the maintainer can do this, because it needs their GitBook and GitHub accounts. The files must be on `main` first.

1. Sign in to gitbook.com with GitHub and create a site.
2. Open **Git Sync**, and install the GitBook app for **this repository only**. It needs write access, because GitBook can also commit edits made on its website.
3. Choose the repository and the branch `main`.
4. Direction: **GitHub to GitBook**. The other way would replace `site/` with GitBook's empty pages.
5. Check the pages, then publish. GitBook gives the site an address.

GitBook's free plan includes Git Sync for one user. Its [Community plan](https://gitbook.com/docs/account-and-billing/plans/community) is free for open-source projects, by application.

`main` is protected against force-pushes; whether GitBook's own commits pass its rules is not checked. Editing here and not on GitBook's website avoids the question.
