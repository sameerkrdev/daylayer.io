// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/snippet_library.h"

#include <array>

namespace daylayer::core {

namespace {

struct Ready {
    const char16_t* name;
    const char16_t* keyword;
    const char16_t* tag;
    const char16_t* text;
};

constexpr auto kReady = std::to_array<Ready>({
    {.name = u"Thanks for the quick reply",
     .keyword = u";thx",
     .tag = u"mail",
     .text = u"Hi {argument name=\"name\"},\n\nThanks for getting back to me so quickly. "
             u"{cursor}\n\nBest,\n"},
    {.name = u"Ask again politely",
     .keyword = u";again",
     .tag = u"mail",
     .text = u"Hi {argument name=\"name\"},\n\nDid you have a chance to look at "
             u"{argument name=\"topic\"}? No hurry, I just want to be sure it did not get "
             u"lost.\n\nBest,\n"},
    {.name = u"Say no to a meeting",
     .keyword = u";nomeet",
     .tag = u"mail",
     .text = u"Thanks for asking me. I cannot join on {argument name=\"day\"}, but you can send me "
             u"your questions and I will answer them in writing.{cursor}"},
    {.name = u"Out of office",
     .keyword = u";ooo",
     .tag = u"mail",
     .text = u"Hi,\n\nI am away until {argument name=\"date\"} and read my mail again after "
             u"that. If it cannot wait, please write to {argument name=\"colleague\"}.\n\nBest,\n"},
    {.name = u"Offer times to meet",
     .keyword = u";times",
     .tag = u"mail",
     .text = u"Would one of these times suit you?\n\n- {argument name=\"first\"}\n- "
             u"{argument name=\"second\"}\n\nIf not, tell me what does and I will move things."},
    {.name = u"Meeting notes",
     .keyword = u";meet",
     .tag = u"notes",
     .text = u"## {argument name=\"meeting\"}, {date format=\"d MMMM yyyy\"}\n\nWho was "
             u"there: \n\n### What we talked about\n\n- {cursor}\n\n### What we decided\n\n- "
             u"\n\n### Who does what\n\n- [ ] \n"},
    {.name = u"Notes of the day",
     .keyword = u";day",
     .tag = u"notes",
     .text = u"## {date format=\"EEEE d MMMM\"}\n\nDone:\n- {cursor}\n\nNext:\n- \n\nIn the "
             u"way:\n- \n"},
    {.name = u"Decision to remember",
     .keyword = u";decide",
     .tag = u"notes",
     .text = u"### {argument name=\"decision\"} ({date format=\"yyyy-MM-dd\"})\n\nWhy: "
             u"{cursor}\nInstead of: \nLook at it again: \n"},
    {.name = u"Bug report",
     .keyword = u";bug",
     .tag = u"work",
     .text = u"**What I did**\n1. {cursor}\n\n**What I expected**\n\n\n**What happened**\n\n\n"
             u"**Version and system**\n"},
    {.name = u"Pull request description",
     .keyword = u";pr",
     .tag = u"work",
     .text = u"## What changes\n\n{cursor}\n\n## Why\n\n\n## How I tested it\n\n- [ ] \n"},
    {.name = u"Please change this first",
     .keyword = u";review",
     .tag = u"work",
     .text = u"Thanks for this! One thing before it can go in: {cursor}\n\nThe rest looks good to "
             u"me."},
    {.name = u"Commit message",
     .keyword = u";commit",
     .tag = u"work",
     .text = u"{argument name=\"type\" options=\"feat|fix|docs|refactor|test|chore\"}: "
             u"{argument name=\"change\"}\n\n{cursor}"},
    {.name = u"Date for file names",
     .keyword = u";date",
     .tag = u"small",
     .text = u"{date format=\"yyyy-MM-dd\"}"},
    {.name = u"Date and time",
     .keyword = u";now",
     .tag = u"small",
     .text = u"{date format=\"yyyy-MM-dd HH:mm\"}"},
    {.name = u"A week from today",
     .keyword = u";week",
     .tag = u"small",
     .text = u"{date offset=\"+1w\" format=\"EEEE d MMMM\"}"},
    {.name = u"New unique id", .keyword = u";uuid", .tag = u"small", .text = u"{uuid}"},
    {.name = u"Copied text as a quote",
     .keyword = u";quote",
     .tag = u"small",
     .text = u"> {clipboard | trim}\n\n{cursor}"},
    {.name = u"Copied link in Markdown",
     .keyword = u";link",
     .tag = u"small",
     .text = u"[{argument name=\"words\"}]({clipboard | trim})"},
});

} // namespace

QList<PaletteStore::Entry> snippetLibrary() {
    QList<PaletteStore::Entry> result;
    for (const Ready& ready : kReady) {
        result.append({.name = QString::fromUtf16(ready.name),
                       .value = QString::fromUtf16(ready.text),
                       .keyword = QString::fromUtf16(ready.keyword),
                       .tags = {QString::fromUtf16(ready.tag)}});
    }
    return result;
}

} // namespace daylayer::core
