// SPDX-License-Identifier: GPL-3.0-or-later
// What all desktop widgets are made of: the colours of paper, texts, boxes and buttons.
import Clutter from 'gi://Clutter';
import Pango from 'gi://Pango';
import St from 'gi://St';

// Colours of our own; notes are the same in the light and the dark look, as paper is.
export const PAPER = {
    lemon: '#fbeeb0', peach: '#fbd8c0', rose: '#f9d3dc',
    lilac: '#e2d8f7', sky: '#cfe4f8', mint: '#d0eed9',
};
export const INK = '#2b2a27';
export const FAINT_INK = '#6b675d';

export const px = size => size * St.ThemeContext.get_for_stage(global.stage).scale_factor;

export function rgba(color, opacity) {
    const part = at => parseInt(color.slice(at, at + 2), 16);
    return `rgba(${part(1)}, ${part(3)}, ${part(5)}, ${opacity})`;
}

// Sizes in style sheets are scaled by the shell itself.
export function text(words, {size = 13, color, bold = false, align = '', wrap = false} = {}) {
    const label = new St.Label({
        text: words ?? '',
        style: `font-size: ${size}px; color: ${color};${bold ? ' font-weight: bold;' : ''}` +
            `${align ? ` text-align: ${align};` : ''}`,
    });
    if (wrap) {
        label.clutter_text.line_wrap = true;
        label.clutter_text.line_wrap_mode = Pango.WrapMode.WORD_CHAR;
        label.clutter_text.ellipsize = Pango.EllipsizeMode.NONE;
    }
    return label;
}

export function box(vertical, spacing = 0, more = {}) {
    return new St.BoxLayout({
        orientation: vertical ? Clutter.Orientation.VERTICAL : Clutter.Orientation.HORIZONTAL,
        style: `spacing: ${spacing}px;`, ...more,
    });
}

// A button with a word or an icon, for the mouse, the keyboard and the screen reader.
export function button({label, icon, name, colors, size = 15, filled = false, checked, onClick}) {
    const front = filled ? colors.onAccent : colors.text;
    const back = filled ? colors.accent : rgba(colors.text, 0.08);
    const look = lit => `border-radius: 8px; padding: 4px 8px; color: ${front};` +
        `font-size: ${size}px; background-color: ${lit && !filled ? rgba(colors.text, 0.18) : back};` +
        `border: 2px solid ${lit === 'focus' ? colors.accent : 'transparent'};`;
    const it = new St.Button({
        can_focus: true, reactive: true, track_hover: true, accessible_name: name ?? label,
        style: look(checked), toggle_mode: false,
        child: icon
            ? new St.Icon({icon_name: icon, icon_size: size + 1, style: `color: ${front};`})
            : new St.Label({text: label, x_align: Clutter.ActorAlign.CENTER}),
    });
    const update = () => {
        let lit = Boolean(checked) || it.hover;
        if (it.has_key_focus())
            lit = 'focus';
        it.style = look(lit);
    };
    it.connect('notify::hover', update);
    it.connect('key-focus-in', update);
    it.connect('key-focus-out', update);
    it.connect('clicked', () => onClick());
    return it;
}
