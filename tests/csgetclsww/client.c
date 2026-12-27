#include "../cswindowaa/api.h"
void start(void) {
    probe_change(WideClass | WideCreate, FetchOnly | AsClass | ViaWide);
}
