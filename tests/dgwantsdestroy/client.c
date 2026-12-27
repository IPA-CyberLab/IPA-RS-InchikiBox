#include "../dgbase/api.h"
void start(void) {
    navigate(KeyRelay, 256, 9, TrackControls | StopOnCode, 4);
}
