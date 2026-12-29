#ifndef MODEL_HOLD_ACTION_H
#define MODEL_HOLD_ACTION_H
#include <stdbool.h>
// W-260: hold-to-restart / hold-to-forfeit. Pure timer logic, no raylib.
// Holding the key fills a bar over HOLD_ACTION_SECONDS; a tick plays at every
// HOLD_ACTION_TICK_SECONDS mark before that, and the action fires once at the
// end. Releasing early drops the progress to 0. After it fires the key must be
// released before it can arm again, so one long hold never restarts twice.
#define HOLD_ACTION_SECONDS 2.0f
#define HOLD_ACTION_TICK_SECONDS 0.5f
typedef enum HoldActionEvent {
    HOLD_EVENT_NONE = 0,
    HOLD_EVENT_TICK,     // crossed a 0.5 s / 1.0 s / 1.5 s mark this update
    HOLD_EVENT_TRIGGER   // reached 2.0 s: restart or forfeit now
} HoldActionEvent;
typedef enum HoldOutcome {
    HOLD_OUTCOME_RESTART = 0,       // solo: same mode and character, new seed
    HOLD_OUTCOME_FORFEIT_BOT,       // vs bot: the player loses this game
    HOLD_OUTCOME_FORFEIT_ONLINE     // online: lose the round, the peer is told
} HoldOutcome;
typedef struct HoldAction {
    float held;       // seconds the key has been held while armed
    int ticks;        // tick marks already played this hold
    bool latched;     // fired; waits for a release
} HoldAction;
void holdActionReset(HoldAction *h);
// One update. `down`: the key is held; `enabled`: a live, unpaused game. A
// disabled update behaves like a release (progress back to 0).
HoldActionEvent holdActionUpdate(HoldAction *h, bool down, bool enabled, float dt);
// 0..1 fill of the bar; 0 when nothing is held (the bar is hidden then).
float holdActionProgress(const HoldAction *h);
bool holdActionVisible(const HoldAction *h);
HoldOutcome holdActionOutcome(bool online, bool hasBot);
// "RESTART" in solo, "FORFEIT" otherwise.
const char *holdActionLabel(HoldOutcome outcome);
#endif
