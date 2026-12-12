#pragma once
#include <QString>

class AppCore;
class Ui;
class VideoWindow;

// Saves pictures of the interface states (--shots), for approval and for the documentation.
void takeShots(const QString& dir, Ui& ui, AppCore& core, VideoWindow& video);
