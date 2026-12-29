#include "model/holdAction.h"
// Frame times summed in float fall a hair short (60 x 1/60 < 1.0), so the
// marks count as reached within this much.
#define HOLD_EPS 1e-4f
void holdActionReset(HoldAction *h) {
    h->held = 0.0f;
    h->ticks = 0;
    h->latched = false;
}
HoldActionEvent holdActionUpdate(HoldAction *h, bool down, bool enabled, float dt) {
    if (!down || !enabled) {
        holdActionReset(h);
        return HOLD_EVENT_NONE;
    }
    if (h->latched) return HOLD_EVENT_NONE;
    if (dt < 0.0f) dt = 0.0f;
    h->held += dt;
    if (h->held + HOLD_EPS >= HOLD_ACTION_SECONDS) {
        h->held = 0.0f;
        h->ticks = 0;
        h->latched = true;
        return HOLD_EVENT_TRIGGER;
    }
    int marks = (int)((h->held + HOLD_EPS) / HOLD_ACTION_TICK_SECONDS);
    if (marks > h->ticks) {
        h->ticks = marks;
        return HOLD_EVENT_TICK;
    }
    return HOLD_EVENT_NONE;
}
float holdActionProgress(const HoldAction *h) {
    if (h->latched) return 0.0f;
    float p = h->held / HOLD_ACTION_SECONDS;
    return p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
}
bool holdActionVisible(const HoldAction *h) {
    return !h->latched && h->held > 0.0f;
}
HoldOutcome holdActionOutcome(bool online, bool hasBot) {
    if (online) return HOLD_OUTCOME_FORFEIT_ONLINE;
    return hasBot ? HOLD_OUTCOME_FORFEIT_BOT : HOLD_OUTCOME_RESTART;
}
const char *holdActionLabel(HoldOutcome outcome) {
    return outcome == HOLD_OUTCOME_RESTART ? "RESTART" : "FORFEIT";
}
