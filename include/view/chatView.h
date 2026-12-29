#ifndef VIEW_CHATVIEW_H
#define VIEW_CHATVIEW_H
// W-320 / W-321: the room-code chip and the chat on screen.
//  - Lobby (host and joiner, also between series): a permanent panel in the
//    bottom-left corner, log above an always-visible "message..." line; a
//    click on it or simply typing focuses it. Above it the room-code chip with
//    a copy button (Ctrl+C copies too); the chip outlives the host's popup.
//  - Match (solo, vs bot, online): a slim column at the left edge, between the
//    Back button and the stats panel, left of the hold and meters. The chat
//    key (default T, Settings -> Controls) or "/" opens its input; Enter sends,
//    Esc closes. Lines show there for a few seconds with the input closed.
// While the input is open the keyboard is captured (uiSetKeyCapture): no game
// key, Enter, Esc-back or hold-R fires; the game keeps running underneath.
#include "raylib.h"
#include <stdbool.h>
#include "model/gameState.h"
#include "view/menu.h"
Rectangle lobbyCodeChipRect(void);
Rectangle lobbyChipCopyRect(void);
Rectangle lobbyCopiedToastRect(void);
Rectangle chatLobbyPanelRect(void);
Rectangle chatLobbyInputRect(void);
// The chip shows whenever the lobby has a code to share (web: the room code,
// native host: its address). It does not depend on the host popup.
bool lobbyChipVisible(const GameState *gs);
// The "copied!" confirmation is up.
bool lobbyCopiedVisible(const GameState *gs);
// The in-match column for this layout. False when the layout leaves no room
// beside the board (a custom Start X); the column is then not drawn.
bool chatColumnRect(const GameState *gs, Rectangle *out);
// The column is on screen: the input is open or a line is still showing.
bool chatColumnVisible(const GameState *gs);
// True where the chat lives: the lobby and a match (not paused).
bool chatAvailable(const GameState *gs);
// Once per frame, before the menus read keys: open/close, typing, Enter,
// Esc, the lobby's copy button and Ctrl+C. Sets the key capture.
void chatFrame(GameState *gs);
void chatDrawLobby(GameState *gs);
void chatDrawMatch(GameState *gs);
// Puts the invite on the clipboard and starts the "copied!" toast.
void chatCopyInvite(GameState *gs);
// The text an invite copy puts on the clipboard (code + join link on the web).
void chatInviteForLobby(const GameState *gs, char *out, size_t cap);
// Clipboard: navigator.clipboard with a textarea/execCommand fallback on the
// web, raylib's SetClipboardText natively.
void clipboardCopy(const char *text);
// Web: a ?room=ABCD in the page URL (an invite link). Fills `out` with the
// code and returns true once; the Online menu then opens the join prompt.
bool chatTakeUrlRoom(char *out, size_t cap);
#endif
