#ifndef MENU_H
#define MENU_H

#include "model/board.h"
#include "net/network.h"
#include <enet/enet.h>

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
    multiplayerMenu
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

    void (*handle) (struct MainMenu *self);
} MainMenu;

typedef struct SoloMenu {
    MenuButton *exit;
    MenuButtonExtend *justMe;
    MenuButtonExtend *vsBot;

    void (*handle) (struct SoloMenu *self);
} SoloMenu;

typedef enum BotFieldKind {
    BOTFIELD_DOUBLE,
    BOTFIELD_INT,
    BOTFIELD_PPS_SLIDER
} BotFieldKind;

typedef struct BotField {
    const char *label;
    void *target;
    BotFieldKind kind;
    double minValue;
    double maxValue;
    bool enabled;
    Rectangle rect;
    Rectangle minusRect; // lookahead - button (INT fields only)
    Rectangle plusRect;  // lookahead + button (INT fields only)
} BotField;

typedef struct BotMenu {
    MenuButton *exit;
    MenuButton *start;
    BotField *fields;
    int fieldCount;
    int editingField;
    char editBuffer[32];

    void (*handle) (struct BotMenu *self);
} BotMenu;

typedef struct OnlineMenu {
    MenuButton *exit;
    MenuButtonExtend *host;
    MenuButtonExtend *join;

    char username[25];
    int userLen;

    void (*handle) (struct OnlineMenu *self);
} OnlineMenu;

typedef struct LobbyMenu {
    MenuButton *exit;
    
    MenuButton *start;

    void (*handle) (struct MenuState *self);
} LobbyMenu;

typedef enum SettingType {
    SETTING_INT,
    SETTING_FLOAT,
    SETTING_SLIDER,
    SETTING_KEY,
    SETTING_COLOR,
    SETTING_RESOLUTION
} SettingType;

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
    SettingField *fields;
    int fieldCount;
    int editingField;
    char editBuffer[32];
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

    void (*handle) (struct MultiplayerMenu *self);
};

typedef struct MenuState {
    WhichMenu whichMenu;
    bool running;
    GameState *gameState;
    Settings *settings;
    bool listeningForBind;
    bool promptHost;
    bool promptJoin;
    bool getUser;
    bool isHosting;
    int *bindTarget;

    char joinIpBuffer[16];
    int joinIpLength;

    MainMenu *mainMenu;
    SoloMenu *soloMenu;
    BotMenu *botMenu;
    OnlineMenu *onlineMenu;
    LobbyMenu *lobbyMenu;
    SettingsMenu *settingsMenu;
    GamingMenu *gamingMenu;
    MultiplayerMenu *multiplayerMenu;
    
    void (*handle) (struct MenuState *self);
} MenuState;

MenuState *createMenuState(GameState *gameState);
    MenuButton *createExitButton();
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
        void getUsername(MenuState *menu);
    LobbyMenu *createLobbyMenu();
        void drawLobby(MenuState *menu);
        MenuButton *createStartButton();
    SettingsMenu *createSettingsMenu(Settings *settings);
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
void drawActionText(GameState *gameState);
void promptHost(MenuState *menuState);
void promptJoin(MenuState *menuState);



#endif