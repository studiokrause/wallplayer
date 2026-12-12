#pragma once

// The part of a file that is played, in seconds. out = 0: up to the end of the file.
struct Trim {
    double in = 0, out = 0;
};
