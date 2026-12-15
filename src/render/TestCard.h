#pragma once
#include <QImage>
#include <QSize>
#include <QString>

namespace render {

// Pictures for setting up a projector: a grid for the geometry, and a chart for the colours.
enum class TestCard { None = 0, Grid, Colour };

// Drawn pixel for pixel in the given size. The corners carry the numbers of the corner pin; "real" is the
// size written on the card (the small preview of the panel gets a card of its own), "clock" the time on it.
QImage drawTestCard(TestCard kind, QSize size, QSize real, const QString& clock);

}  // namespace render
