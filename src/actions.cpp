#include "actions.h"

static const ActionInfo kActionInfo[] = {
#define SAMTV_X(id, name, code, flags) {name, (uint8_t)(code), (uint8_t)(flags)},
    SAMTV_ACTIONS(SAMTV_X)
#undef SAMTV_X
};

const ActionInfo& actionInfo(Action a) {
    uint8_t i = (uint8_t)a;
    if (i >= (uint8_t)Action::Count) i = 0;
    return kActionInfo[i];
}
