#ifndef MENU_H
#define MENU_H
#include "model/board.h"
#include "net/network.h"
#include "net/profile.h"
#include "shared/characters.h"
#include "view/fonts.h"
#include "view/ui.h"
#ifndef WEB_BUILD
#include <enet/enet.h>
#endif
// Main/solo menus: a left column of buttons under the logotype (W-118).
#define MENU_COL_X 80.0f
#define MENU_COL_Y 330.0f
#define MENU_BTN_W 440.0f
#define MENU_BTN_H 64.0f
#define MENU_BTN_GAP 16.0f
#define MENU_LOGO_Y 196.0f
typedef struct GameState GameState;
typedef struct MultiplayerMenu MultiplayerMenu;
typedef struct MenuState MenuState;
typedef enum WhichMenu {
    mainMenu,
    soloMenu,
    botMenu,
    onlineMenu,
    lobbyMenu,
    settingsMenu,
    gamingMenu,
    multiplayerMenu,
    charMenu,
    createMenu,
    mpCharMenu,
    loginMenu,
    profileMenu
} WhichMenu;
// The resolutions Settings offers (tests sweep all of them).
#define RESOLUTION_COUNT 4
extern const int RESOLUTIONS[RESOLUTION_COUNT][2];
void applyResolution(Settings *settings, int k);
typedef struct MenuButton {
    Rectangle rect;
    Vector2 textPos;
    const char *text;
    float fontSize;
    bool wasHovered;
    float hoverAnim;
    double hoverClock;
    UiButtonStyle style;
    bool focused;   // keyboard focus (column menus); drawn like hover
    bool selected;  // the chosen option in a group (preset, character, format)
    bool disabled;  // W-153: drawn desaturated with muted text, ignores hover/press
    bool (*isMouseOnTop) (struct MenuButton *self);
    void (*draw) (struct MenuButton *self);
    void (*highlight) (struct MenuButton *self);
} MenuButton;
typedef struct MenuButtonExtend {
    MenuButton *button;
    void (*extend) (struct MenuButtonExtend *self);
} MenuButtonExtend;
typedef struct MainMenu {
    MenuButton *exit;
    MenuButtonExtend *solo;
    MenuButtonExtend *online;
    MenuButtonExtend *settings;
    int focus;
    void (*handle) (struct MainMenu *self);
} MainMenu;
typedef struct CreateMenu {
    MenuButton *exit;
    MenuButtonExtend *botBtn;
    MenuButtonExtend *charBtn;
} CreateMenu;
typedef struct SoloMenu {
    MenuButton *exit;
    MenuButtonExtend *justMe;
    MenuButtonExtend *vsBot;
    int focus;
    void (*handle) (struct SoloMenu *self);
} SoloMenu;
typedef enum BotFieldKind {
    BOTFIELD_DOUBLE,
    BOTFIELD_INT,
    BOTFIELD_PPS_SLIDER,
    BOTFIELD_BOOL
} BotFieldKind;
typedef struct BotField {
    const char *label;
    void *target;
    BotFieldKind kind;
    double minValue;
    double maxValue;
    bool enabled;
    Rectangle rect;
    Rectangle minusRect;
    Rectangle plusRect;
} BotField;
typedef struct BotMenu {
    MenuButton *exit;
    MenuButton *start;
    Settings *settings;
    GameState *gameState;
    BotField *fields;
    int fieldCount;
    int editingField;
    char editBuffer[32];
    float repeatTimer;
    MenuButton *presetButtons[BOT_PRESET_COUNT];
    int activePreset;
    int difficulty;
    const char *settingsPath;
    MenuButton *charButtons[MAX_CHARACTERS + 1];
    int charButtonCount;
    int selectedChar;
    CharacterDef chars[MAX_CHARACTERS];
    int charCount;
    WhichMenu returnMenu;
    void (*handle) (struct BotMenu *self);
} BotMenu;
typedef struct OnlineMenu {
    MenuButton *exit;
    MenuButtonExtend *host;
    MenuButtonExtend *join;
    MenuButtonExtend *profile;
    int focus;  // column-menu keyboard focus (W-148)
    void (*handle) (struct OnlineMenu *self);
} OnlineMenu;
#define LOGIN_EMAIL_MAX 96
#define LOGIN_PASSWORD_MAX 64
typedef struct LoginMenu {
    MenuButton *exit;
    MenuButton *login;
    MenuButton *signup;
    MenuButton *guest;
    Rectangle emailRect;
    Rectangle passwordRect;
    int activeField;
    float repeatTimer[2];
    char email[LOGIN_EMAIL_MAX];
    int emailLen;
    char password[LOGIN_PASSWORD_MAX];
    int passwordLen;
    void (*handle) (struct MenuState *self);
} LoginMenu;
typedef struct ProfileMenu {
    MenuButton *exit;
    MenuButton *save;
    MenuButton *logout;
    Rectangle usernameRect;
    Rectangle statsRect;
    char username[PROFILE_USERNAME_MAX];
    char usernameBefore[PROFILE_USERNAME_MAX];  // restored when Esc cancels the edit
    int usernameLen;
    bool editing;
    float repeatTimer;
    void (*handle) (struct MenuState *self);
} ProfileMenu;
typedef struct LobbyMenu {
    MenuButton *exit;
    MenuButton *start;
    Texture2D sitLisa;
    Texture2D sitJiawei;
    void (*handle) (struct MenuState *self);
} LobbyMenu;
// Online character select layout (W-206): cards raised, a bar underneath.
#define MP_TITLE_Y 46.0f
#define MP_CARD_Y 104.0f
#define MP_BAR_Y 704.0f
#define MP_BAR_X 208.0f
#define MP_HINT_Y 858.0f
typedef struct MpCharMenu {
    MenuButton *exit;
    MenuButton *ready;
    MenuButton *bo1;
    MenuButton *bo3;
    MenuButton *bo5;
    CharacterDef chars[MAX_CHARACTERS];  // the duel-card roster (W-206)
    int charCount;
    float lift[MAX_CHARACTERS];
    int selfChar;
    int peerChar;
    bool selfReady;
    bool peerReady;
    void (*handle) (struct MenuState *self);
} MpCharMenu;
typedef enum SettingType {
    SETTING_INT,
    SETTING_FLOAT,
    SETTING_SLIDER,
    SETTING_KEY,
    SETTING_RESOLUTION,
    SETTING_BOOL,
    SETTING_PRESET,
    SETTING_ZEN_STYLE   // W-310: two choice boxes, Classic / Ink
} SettingType;
// W-274: the settings screen is split by a left tab rail. A field's tab
// comes from its section (settingsFieldTab); every key binding lands under
// Controls whatever its section, so a new row in the bindings block of
// createSettingsMenu appears there without touching the tab code.
typedef enum SettingsTab {
    SETTINGS_TAB_DISPLAY,
    SETTINGS_TAB_GRAPHICS,
    SETTINGS_TAB_SOUND,     // W-410: Voice / Spell voices / Sfx / Music (Display had no room)
    SETTINGS_TAB_HANDLING,
    SETTINGS_TAB_CONTROLS,
    SETTINGS_TAB_COLOURS,
    SETTINGS_TAB_COUNT
} SettingsTab;
#define SETTINGS_FIELD_MAX 64
typedef struct SettingField {
    const char *label;
    const char *section;
    SettingType type;
    void *target;
    float minValue;
    float maxValue;
    Rectangle rect;
} SettingField;
typedef struct SettingsMenu {
    MenuButton *exit;
    MenuButtonExtend *save;
    Settings *settings;
    GameState *gameState;
    SettingField *fields;
    int fieldCount;
    int editingField;
    char editBuffer[32];
    float repeatTimer;
    float scroll;                          // the open tab's scroll
    int tab;                               // SettingsTab
    float tabScroll[SETTINGS_TAB_COUNT];   // remembered per tab
    float bindFlash[SETTINGS_FIELD_MAX];   // W-460: seconds left on a swapped key row's flash
    void (*handle) (struct SettingsMenu *self);
} SettingsMenu;
#define BIND_SWAP_FLASH 0.9f
// W-460: binds `key` to the key row whose slot is `target`. A key another key
// row already holds is swapped: that row takes `target`'s old key, and both
// rows flash. Returns how many rows were swapped (0: the key was free).
int settingsBindKey(SettingsMenu *menu, int *target, int key);
void settingsBindFlashStep(SettingsMenu *menu, float dt);   // runs the flashes down
// Screenshot hook: ms >= 0 starts every later swap flash ms old and holds it; < 0 lets them run.
void settingsBindFlashPose(int ms);
// W-460: the open tab's rows are at least this tall (a long tab packs tighter)
#define SETTINGS_ROW_H_MIN 28.0f
typedef struct GamingMenu {
    MenuButton *exit;
    MenuButton *resume;    // pause overlay
    MenuButton *quit;
    int pauseFocus;        // 0 Resume, 1 Quit to menu
    int resultsFocus;      // W-273: results card, 0 Rematch, 1 Menu
    bool rematchRequested; // set by the results card, consumed by the match loop
    void (*handle) (struct GamingMenu *self);
} GamingMenu;
struct MultiplayerMenu {
    MenuButton *exit;
    void (*handle) (struct MultiplayerMenu *self);
};
typedef struct CharMenu {
    MenuButton *exit;
    MenuButton *play;
    Texture2D charTex[MAX_CHARACTERS];
    float lift[MAX_CHARACTERS];  // 0..1 eased: the selected duel card rises
    int charCount;
    int selected;
    CharacterDef chars[MAX_CHARACTERS];
    WhichMenu returnMenu;
    void (*handle) (struct MenuState *self);
} CharMenu;
typedef struct MenuState {
    WhichMenu whichMenu;
    WhichMenu lastMenu;  // whichMenu on the previous handleMenus frame
    bool running;
    GameState *gameState;
    Settings *settings;
    int pendingAction;
    bool listeningForBind;
    bool promptHost;
    bool promptJoin;
    float joinRepeatTimer;
    bool leaderboardStale;
    bool isHosting;
    double copiedAt;
    char toast[48];      // short notice over every screen ("opponent left"), W-205
    float toastTime;     // seconds left on screen
    int *bindTarget;
    char joinIpBuffer[16];
    int joinIpLength;
    MainMenu *mainMenu;
    SoloMenu *soloMenu;
    BotMenu *botMenu;
    OnlineMenu *onlineMenu;
    LoginMenu *loginMenu;
    ProfileMenu *profileMenu;
    LobbyMenu *lobbyMenu;
    MpCharMenu *mpCharMenu;
    SettingsMenu *settingsMenu;
    GamingMenu *gamingMenu;
    MultiplayerMenu *multiplayerMenu;
    CharMenu *charMenu;
    CreateMenu *createMenu;
    void (*handle) (struct MenuState *self);
} MenuState;
MenuState *createMenuState(GameState *gameState);
CharMenu *createCharMenu();
// Username field on the profile screen: Enter keeps the edit, Esc restores it.
void profileBeginEdit(ProfileMenu *menu);
// W-153: Save is enabled only while the username is 3-16 chars.
bool profileSaveEnabled(const ProfileMenu *menu);
// Closes the prompts and fields owned by screen `left` (run when whichMenu changes).
void menuLeaveScreen(MenuState *m, WhichMenu left);
// Called first in handleMenus: runs menuLeaveScreen when whichMenu changed.
void menuTrackScreen(MenuState *m);
void profileEditInput(ProfileMenu *menu);
CreateMenu *createCreateMenu();
void freeCreateMenu(CreateMenu *menu);
void handleCreateMenu(CreateMenu *menu);
void freeCharMenu(CharMenu *menu);
void handleCharMenu(MenuState *menuState);
void handleCharMenuInput(MenuState *menuState);
    MenuButton *createExitButton();
    MenuButtonExtend *createLabeledButton(const char *text, float y);
    MainMenu *createMainMenu();
        MenuButtonExtend *createSoloButton();
        MenuButtonExtend *createOnlineButton();
        MenuButtonExtend *createSettingsButton();
    SoloMenu *createSoloMenu();
        MenuButtonExtend *createJustMeButton();
        MenuButtonExtend *createVsBotButton();
    BotMenu *createBotMenu(GameState *gameState);
        void handleBotMenuInput(MenuState *menuState);
        void layoutBotFields(BotMenu *menu);
    float layoutFields(SettingsMenu *menu);
    const char *settingsTabName(int tab);
    int settingsFieldTab(const SettingField *field);
    Rectangle settingsTabRect(int tab);
    Rectangle settingsListRect(void);
    void settingsSelectTab(SettingsMenu *menu, int tab);
    bool settingsFieldHasHeader(const SettingsMenu *menu, int index);
    int settingsPreviewX(const Settings *s);
    OnlineMenu *createOnlineMenu();
    LoginMenu *createLoginMenu();
    void freeLoginMenu(LoginMenu *menu);
    void handleLoginMenu(MenuState *menuState);
    void loginSignup(MenuState *menuState);
    ProfileMenu *createProfileMenu();
    void freeProfileMenu(ProfileMenu *menu);
    void handleProfileMenu(MenuState *menuState);
    void drawOnlineExtras(MenuState *menuState);
    Rectangle onlineAccountRect(void);
    Rectangle onlineLeaderboardRect(void);
    LobbyMenu *createLobbyMenu();
    MpCharMenu *createMpCharMenu();
    void freeMpCharMenu(MpCharMenu *menu);
    void handleMpCharMenu(MenuState *menuState);
    void enterMpCharMenu(MenuState *menuState);
    Rectangle mpCharCardRect(int index);
    Rectangle mpOpponentPanelRect(void);
    Rectangle mpFormatButtonRect(int i);
    MenuButton *createReadyButton();
        void drawLobby(MenuState *menu);
        MenuButton *createStartButton();
    SettingsMenu *createSettingsMenu(Settings *settings, GameState *gameState);
        MenuButtonExtend *createSaveButton();
    GamingMenu *createGamingMenu();
    MultiplayerMenu *createMultiplayerMenu();
void freeMenuState(MenuState *menuState);
#define TOAST_SECONDS 3.0f
void menuToast(MenuState *menuState, const char *text);
void drawToast(MenuState *menuState);
    void freeMainMenu(MainMenu *menu);
    void freeSoloMenu(SoloMenu *menu);
    void freeBotMenu(BotMenu *menu);
// Difficulty stepper geometry and the two persisted bot choices (each applies
// to the bot's weights, updates the in-memory Settings and saves only that key
// pair to settingsPath).
Rectangle botDifficultyMinusRect(void);
Rectangle botDifficultyPlusRect(void);
Rectangle botDifficultyLabelRect(void);
// W-370: the Bot screen's Series stepper (Single / Bo3 / Bo5 / Bo7), saved as BotSeries.
Rectangle botSeriesMinusRect(void);
Rectangle botSeriesPlusRect(void);
Rectangle botSeriesLabelRect(void);
Rectangle botSeriesTitleRect(void);
void botMenuSetSeries(BotMenu *menu, int format);
void botMenuSetDifficulty(BotMenu *menu, int level);
void botMenuSetPreset(BotMenu *menu, int preset);
    void freeOnlineMenu(OnlineMenu *menu);
    void freeLobbyMenu(LobbyMenu *menu);
    void freeSettingsMenu(SettingsMenu *menu);
    void freeGamingMenu(GamingMenu *menu);
    void freeMultiplayerMenu(MultiplayerMenu *menu);
void handleMenus(MenuState *menuState);
// Column menus: mouse movement or Up/Down/W/S moves focus; click or Enter/Space
// activates. Returns the activated index or -1.
int menuColumnInput(MenuButtonExtend **items, int n, int *focus);
bool menuEscBack(MenuState *m, bool escPressed);
    void handleMainMenu(MainMenu *menu);
    void handleSoloMenu(SoloMenu *menu);
    void handleBotMenu(BotMenu *menu);
    void handleOnlineMenu(OnlineMenu *menu);
    void handleLobbyMenu(MenuState *menu);
    void handleSettingsMenu(SettingsMenu *menu);
    void handleSettingsMenuInput(MenuState *menuState);
    void handleGamingMenu(GamingMenu *menu);
    void handleMultiplayerMenu(MultiplayerMenu *menu);
bool isMouseOnTop(MenuButton *button);
void drawButton(MenuButton *button);
void highlightButton(MenuButton *button);
void extendButton(MenuButtonExtend *extendButton);
void promptBindingListen(MenuState *menuState);
void bindListenInput(MenuState *menuState);
// Join / Host prompt panel (both prompts use it).
#define PROMPT_PANEL_RECT ((Rectangle){ 500, 300, 600, 200 })
#define BIND_PANEL_RECT ((Rectangle){ 640, 320, 320, 220 })
#define JOIN_CODE_LEN 4
// Festival Night chrome for the online screens (W-145).
void uiModalBackdrop(void);
Rectangle leaderboardRowRect(int i);
Rectangle lobbyCardRect(int side);
Rectangle joinCodeSlotRect(int i);
bool promptOwnsClicks(MenuState *menuState, bool *open);
bool lobbyCanStart(MenuState *menu);
void drawDeathPopup(GameState *gameState);
// W-151: game over stamps a KO seal (vermilion) on the loser's board and a WIN
// seal (gold) on the winner's side, instead of a modal box over the stack.
void drawWinPopup(GameState *player, GameState *bot);
Rectangle endSealRectAt(float boardX, float boardY, const Settings *s);
Color endSealColor(bool loser);
void drawEndSeal(GameState *gs, bool loser);
void drawRightEndSeal(GameState *gs, bool loser);
// Solo / vs-bot pause: Esc or Back during a live match opens it and freezes the
// game; Esc/Enter resume, "Quit to menu" leaves. Returns true while paused.
bool gamingMenuInput(MenuState *menuState, bool escBack);
// W-273: keyboard/mouse on the results card. Returns 1 for Rematch (sets
// gamingMenu->rematchRequested), 2 for Menu (already left), 0 otherwise.
int resultsCardInput(MenuState *menuState);
void drawPauseOverlay(MenuState *menuState);
// display label for a key binding; explicit for letters/digits so wasm builds never show blanks
const char *keyDisplayName(int key);
void drawActionText(GameState *gameState);
void promptHost(MenuState *menuState);
void promptJoin(MenuState *menuState);
Rectangle lobbyCodeCopyRect(MenuState *menuState);
float measureTextWidth(const char *text, float fontSize);
float caretX(Rectangle field, const char *text, float fontSize);
int textFieldVisibleStart(const char *text, float size, float innerW);
float secretDotsX(Rectangle rect, int len);
bool keyRepeatTick(bool held, float dt, float *timer);
#define KEY_REPEAT_DELAY 0.45f
#define KEY_REPEAT_RATE 0.05f
#endif
