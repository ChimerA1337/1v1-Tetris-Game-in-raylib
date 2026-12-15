#ifndef MENU_H
#define MENU_H
#include "model/board.h"
#include "net/network.h"
#include "net/profile.h"
#include "shared/characters.h"
#ifndef WEB_BUILD
#include <enet/enet.h>
#endif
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
typedef struct MenuButton {
    Rectangle rect;
    Color color;
    Vector2 textPos;
    const char *text;
    Font font;
    float fontSize;
    Color textColor;
    float spacing;
    bool wasHovered;
    float hoverAnim;
    double hoverClock;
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
    MenuButtonExtend *create;
    MenuButtonExtend *bot;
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
    void (*handle) (struct OnlineMenu *self);
} OnlineMenu;
#define LOGIN_EMAIL_MAX 96
#define LOGIN_CODE_MAX 8
typedef struct LoginMenu {
    MenuButton *exit;
    MenuButton *sendCode;
    MenuButton *verify;
    MenuButton *guest;
    Rectangle emailRect;
    Rectangle codeRect;
    int activeField;
    float repeatTimer[2];
    char email[LOGIN_EMAIL_MAX];
    int emailLen;
    char code[LOGIN_CODE_MAX];
    int codeLen;
    bool codeSent;
    void (*handle) (struct MenuState *self);
} LoginMenu;
typedef struct ProfileMenu {
    MenuButton *exit;
    MenuButton *save;
    MenuButton *logout;
    Rectangle usernameRect;
    Rectangle statsRect;
    char username[PROFILE_USERNAME_MAX];
    int usernameLen;
    bool editing;
    float repeatTimer;
    void (*handle) (struct MenuState *self);
} ProfileMenu;
typedef struct LobbyMenu {
    MenuButton *exit;
    MenuButton *start;
    void (*handle) (struct MenuState *self);
} LobbyMenu;
typedef struct MpCharMenu {
    MenuButton *exit;
    MenuButton *lisa;
    MenuButton *jiawei;
    MenuButton *ready;
    MenuButton *bo3;
    MenuButton *bo5;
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
    SETTING_COLOR,
    SETTING_RESOLUTION,
    SETTING_BOOL,
    SETTING_PRESET
} SettingType;
typedef struct SettingField {
    const char *label;
    const char *section;
    SettingType type;
    void *target;
    float minValue;
    float maxValue;
    bool advanced;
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
    float scroll;
    bool colorPickerOpen;
    int colorField;
    Rectangle panelRect;
    Rectangle planeRect;
    Rectangle sliderRect;
    Font smallFont;
    bool customFontLoaded;
    void (*handle) (struct SettingsMenu *self);
} SettingsMenu;
typedef struct GamingMenu {
    MenuButton *exit;
    void (*handle) (struct GamingMenu *self);
} GamingMenu;
struct MultiplayerMenu {
    MenuButton *exit;
    MenuButton *rematchAccept;
    MenuButton *rematchDecline;
    void (*handle) (struct MultiplayerMenu *self);
};
#define CHAR_FIELD_COUNT 9
typedef struct CharMenu {
    MenuButton *exit;
    MenuButton *play;
    MenuButton *save;
    MenuButton *newChar;
    MenuButton *charButton[MAX_CHARACTERS];
    MenuButton *editButton[MAX_CHARACTERS];
    int charCount;
    int selected;
    CharacterDef chars[MAX_CHARACTERS];
    int editingField;
    char editBuffer[CHAR_NAME_LEN];
    float repeatTimer;
    Rectangle fieldRect[CHAR_FIELD_COUNT];
    WhichMenu returnMenu;
    void (*handle) (struct MenuState *self);
} CharMenu;
typedef struct MenuState {
    WhichMenu whichMenu;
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
    OnlineMenu *createOnlineMenu();
        MenuButtonExtend *createHostButton();
        MenuButtonExtend *createJoinButton();
        MenuButtonExtend *createProfileButton();
    LoginMenu *createLoginMenu();
    void freeLoginMenu(LoginMenu *menu);
    void handleLoginMenu(MenuState *menuState);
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
    MenuButton *createMpCharButton(const char *text, float x, float y);
    MenuButton *createReadyButton();
        void drawLobby(MenuState *menu);
        MenuButton *createStartButton();
    SettingsMenu *createSettingsMenu(Settings *settings, GameState *gameState);
        void loadSettingsMenuFont(SettingsMenu *menu);
        MenuButtonExtend *createSaveButton();
    GamingMenu *createGamingMenu();
    MultiplayerMenu *createMultiplayerMenu();
void freeMenuState(MenuState *menuState);
    void freeMainMenu(MainMenu *menu);
    void freeSoloMenu(SoloMenu *menu);
    void freeBotMenu(BotMenu *menu);
    void freeOnlineMenu(OnlineMenu *menu);
    void freeLobbyMenu(LobbyMenu *menu);
    void freeSettingsMenu(SettingsMenu *menu);
    void freeGamingMenu(GamingMenu *menu);
    void freeMultiplayerMenu(MultiplayerMenu *menu);
void handleMenus(MenuState *menuState);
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
void drawDeathPopup(GameState *gameState);
void drawWinPopup(GameState *gameState);
float textWidthUpper(const char *s, float fontSize);
// display label for a key binding; explicit for letters/digits so wasm builds never show blanks
const char *keyDisplayName(int key);
Rectangle endPopupPanel(Settings *s, const char *title, const char *sub);
void drawActionText(GameState *gameState);
void promptHost(MenuState *menuState);
void promptJoin(MenuState *menuState);
Rectangle lobbyCodeCopyRect(MenuState *menuState);
float measureTextWidth(Font font, const char *text, float fontSize);
float caretX(Rectangle field, const char *text, float fontSize);
bool keyRepeatTick(bool held, float dt, float *timer);
#define KEY_REPEAT_DELAY 0.45f
#define KEY_REPEAT_RATE 0.05f
#endif
