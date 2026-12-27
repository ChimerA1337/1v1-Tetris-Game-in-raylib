#ifndef PROFILE_H
#define PROFILE_H
#include <stdbool.h>
#include <stddef.h>
#define PROFILE_URL_MAX 256
#define PROFILE_KEY_MAX 1024
#define PROFILE_TOKEN_MAX 2048
#define PROFILE_ID_MAX 64
#define PROFILE_USERNAME_MAX 17
#define PROFILE_EMAIL_MAX 128
#define PROFILE_STATUS_MAX 160
#define LEADERBOARD_MAX 20
#define ELO_K 32
#define ELO_DEFAULT 1000
#define CONFIG_FILE "data/config.json"
#define SESSION_FILE "data/session.txt"
#define WEB_SESSION_KEY "tetorisu_session"
typedef struct NetConfig {
    char supabaseUrl[PROFILE_URL_MAX];
    char anonKey[PROFILE_KEY_MAX];
    bool loaded;
} NetConfig;
typedef struct Session {
    char accessToken[PROFILE_TOKEN_MAX];
    char refreshToken[PROFILE_TOKEN_MAX];
    char userId[PROFILE_ID_MAX];
    char email[PROFILE_EMAIL_MAX];
    char guestName[PROFILE_USERNAME_MAX];
    bool guest;
    bool valid;
} Session;
typedef struct Profile {
    char id[PROFILE_ID_MAX];
    char username[PROFILE_USERNAME_MAX];
    int elo;
    int wins;
    int losses;
} Profile;
typedef struct LeaderboardEntry {
    char username[PROFILE_USERNAME_MAX];
    int elo;
} LeaderboardEntry;
typedef struct HttpRequest {
    const char *method;
    const char *url;
    const char *headers;
    const char *body;
} HttpRequest;
typedef int (*HttpTransportFn)(const HttpRequest *req, char *respBody, size_t respSize, long *statusOut);
typedef struct AccountState {
    NetConfig config;
    Session session;
    Profile profile;
    bool profileLoaded;
    LeaderboardEntry leaderboard[LEADERBOARD_MAX];
    int leaderboardCount;
    char statusMsg[PROFILE_STATUS_MAX];
    bool statusInfo;
} AccountState;
AccountState *createAccountState(void);
void freeAccountState(AccountState *account);
void profileSetTransport(HttpTransportFn fn);
int httpRequest(const HttpRequest *req, char *respBody, size_t respSize, long *statusOut);
bool loadNetConfig(NetConfig *cfg, const char *path);
void accountLoadConfig(AccountState *account);
void accountRestoreSession(AccountState *account);
void accountSaveSession(AccountState *account);
void accountClearSession(AccountState *account);
bool saveSessionFile(const Session *session, const char *path);
bool loadSessionFile(Session *session, const char *path);
void sessionToJson(const Session *session, char *out, size_t outSize);
bool sessionFromJson(const char *json, Session *session);
void sanitizeUsername(const char *email, char *out, size_t outSize);
void uniquifyUsername(const char *base, int attempt, char *out, size_t outSize);
int eloNewRating(int rating, int opponentRating, double score, int k);
bool parseAuthJson(const char *json, Session *session);
bool parseProfileJson(const char *json, Profile *profile);
int parseLeaderboardJson(const char *json, LeaderboardEntry *out, int maxEntries);
bool jsonGetString(const char *json, const char *key, char *out, size_t outSize);
bool jsonGetInt(const char *json, const char *key, long *out);
int accountLogin(AccountState *account, const char *email, const char *password);
int accountSignup(AccountState *account, const char *email, const char *password);
#define PASSWORD_MIN_LEN 6
#define SIGNUP_PENDING 5 /* accountSignup: account made, email confirmation required, no session */
#define SIGNUP_CONFIRM_MSG "check your email to confirm, then log in"
#define SIGNUP_SHORT_PASSWORD_MSG "password needs at least 6 characters"
int accountLoginGuest(AccountState *account);
bool isGuestId(const char *id);
int accountFetchProfile(AccountState *account);
int accountUpdateUsername(AccountState *account, const char *username);
int accountFetchLeaderboard(AccountState *account);
int accountReportMatchResult(AccountState *account, const char *opponentId, bool won);
#endif
