/* gui/bridge/palette.cpp: the grid's colours from huewire's scheme (B15).
** gui/bridge/CONTRACT.md */
#include "palette.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

static QString		scheme_path();
static QJsonObject	scheme_side(const QJsonObject &schemes);
static QColor		role(const QJsonObject &side, const char *name,
						const char *fallback);

Palette	palette_load()
{
	QFile		file(scheme_path());
	QJsonObject	side;

	if (file.open(QIODevice::ReadOnly))
		side = scheme_side(QJsonDocument::fromJson(file.readAll())
				.object().value("schemes").toObject());
	return (Palette{
		role(side, "accent", "#3daee9"),
		role(side, "surface2", "#2a2a33"),
		role(side, "fg", "#dcd7ba"),
		role(side, "surface0", "#1f1f29")});
}

/* $XDG_CACHE_HOME/huewire/scheme.json, else ~/.cache's */
static QString	scheme_path()
{
	QString	cache;

	cache = qEnvironmentVariable("XDG_CACHE_HOME");
	if (cache.isEmpty())
		cache = QDir::homePath() + "/.cache";
	return (cache + "/huewire/scheme.json");
}

/* "single", else a pair's "dark" (as huewire's sway target picks) */
static QJsonObject	scheme_side(const QJsonObject &schemes)
{
	if (schemes.contains("single"))
		return (schemes.value("single").toObject());
	return (schemes.value("dark").toObject());
}

static QColor	role(const QJsonObject &side, const char *name,
					const char *fallback)
{
	QColor	colour(side.value(name).toString());

	if (!colour.isValid())
		colour = QColor(fallback);
	return (colour);
}
