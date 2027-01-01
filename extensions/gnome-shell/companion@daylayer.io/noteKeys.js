// SPDX-License-Identifier: GPL-3.0-or-later
// What can be done while a sticky note is written, with its keys (NOT-143): those of Notion, and
// those of Daylayer's notes window where they differ. It knows nothing of the shell, so that Node
// can check it.
export const ACTIONS = [
    {id: 'heading1', name: 'Heading 1', keys: ['Ctrl+Shift+1', 'Ctrl+Alt+1'], menu: true},
    {id: 'heading2', name: 'Heading 2', keys: ['Ctrl+Shift+2', 'Ctrl+Alt+2'], menu: true},
    {id: 'heading3', name: 'Heading 3', keys: ['Ctrl+Shift+3', 'Ctrl+Alt+3'], menu: true},
    {id: 'text', name: 'Ordinary text', keys: ['Ctrl+Shift+0', 'Ctrl+Alt+0'], menu: true},
    {id: 'task', name: 'To-do list', keys: ['Ctrl+Shift+4', 'Ctrl+Alt+9'], menu: true},
    {id: 'item', name: 'List', keys: ['Ctrl+Shift+5', 'Ctrl+Alt+8'], menu: true},
    {id: 'number', name: 'Numbered list', keys: ['Ctrl+Shift+6', 'Ctrl+Alt+7'], menu: true},
    {id: 'quote', name: 'Quote', keys: ['Ctrl+Alt+Q'], menu: true},
    {id: 'codeBlock', name: 'Code block', keys: ['Ctrl+Shift+8', 'Ctrl+Alt+C'], menu: true},
    {id: 'table', name: 'Table', keys: [], menu: true},
    {id: 'rule', name: 'Divider', keys: [], menu: true},
    {id: 'picture', name: 'Picture…', keys: [], menu: true},
    {id: 'bold', name: 'Bold', keys: ['Ctrl+B']},
    {id: 'italic', name: 'Italic', keys: ['Ctrl+I']},
    {id: 'underline', name: 'Underline', keys: ['Ctrl+U']},
    {id: 'strike', name: 'Strike through', keys: ['Ctrl+Shift+S', 'Ctrl+Shift+X']},
    {id: 'mark', name: 'Highlight', keys: ['Ctrl+Shift+H'], menu: true},
    {id: 'code', name: 'Code', keys: ['Ctrl+E'], menu: true},
    {id: 'link', name: 'Link', keys: ['Ctrl+K', 'Ctrl+L'], menu: true},
    {id: 'tick', name: 'Tick the task', keys: ['Ctrl+Enter']},
    {id: 'up', name: 'Move the line up', keys: ['Alt+Up', 'Ctrl+Shift+Up']},
    {id: 'down', name: 'Move the line down', keys: ['Alt+Down', 'Ctrl+Shift+Down']},
    {id: 'double', name: 'Duplicate the line', keys: ['Ctrl+D']},
    {id: 'undo', name: 'Undo', keys: ['Ctrl+Z']},
    {id: 'redo', name: 'Redo', keys: ['Ctrl+Shift+Z', 'Ctrl+Y']},
    {id: 'new', name: 'New sticky note', keys: ['Ctrl+N']},
    {id: 'close', name: 'Stop writing', keys: ['Ctrl+W']},
    {id: 'open', name: 'Open in Notes', keys: ['F11', 'Ctrl+O']},
];

// In a table, in place of the others.
export const TABLE_ACTIONS = [
    {id: 'row', name: 'Row below'},
    {id: 'column', name: 'Column to the right'},
    {id: 'rowGone', name: 'Delete the row'},
    {id: 'columnGone', name: 'Delete the column'},
    {id: 'tableGone', name: 'Delete the table'},
];

export const actionFor = keys => ACTIONS.find(action => action.keys.includes(keys))?.id ?? '';
