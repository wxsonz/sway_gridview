/* gui/bridge/palette.h: the grid's colours, from huewire's scheme when
** there is one (B15). gui/bridge/CONTRACT.md */
#ifndef PALETTE_H
# define PALETTE_H

# include <QColor>

/* the look's colours that follow the desktop's theme */
struct Palette
{
	QColor	accent;		/* the focus ring, the drop slot */
	QColor	card;		/* a window with no frame yet */
	QColor	text;		/* captions; faint, the outlines */
	QColor	caption;	/* behind a caption */
};

/* huewire's scheme (<cache>/huewire/scheme.json: one theme, or a pair's dark
** side) as a Palette; the built-in colours for any role it lacks */
Palette	palette_load();

#endif
