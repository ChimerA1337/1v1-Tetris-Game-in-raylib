#include "net/profile.h"
#ifndef TETORISU_SUPABASE_URL
#define TETORISU_SUPABASE_URL ""
#endif
#ifndef TETORISU_SUPABASE_ANON_KEY
#define TETORISU_SUPABASE_ANON_KEY ""
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#ifndef WEB_BUILD
#include <sys/stat.h>
#endif
#ifdef WEB_BUILD
#include <emscripten.h>
EM_JS(int, webHttp, (const char *method, const char *url, const char *headers, const char *body, char *out, int outSize), {
    try {
        const xhr = new XMLHttpRequest();
        xhr.open(UTF8ToString(method), UTF8ToString(url), false);
        const hs = UTF8ToString(headers || "").split('\n');
        for (const h of hs) {
            const i = h.indexOf(':');
            if (i > 0) xhr.setRequestHeader(h.substring(0, i).trim(), h.substring(i + 1).trim());
        }
        xhr.timeout = 15000;
        xhr.send(body ? UTF8ToString(body) : null);
        const bytes = new TextEncoder().encode(xhr.responseText || "");
        const n = Math.min(bytes.length, outSize - 1);
        HEAPU8.set(bytes.subarray(0, n), out);
        out[n] = 0;
        return xhr.status;
    } catch (e) { return 0; }
});
EM_JS(int, webFetchText, (const char *path, char *out, int outSize), {
    try {
        const xhr = new XMLHttpRequest();
        xhr.open('GET', UTF8ToString(path), false);
        xhr.send(null);
        if (xhr.status !== 200 && xhr.status !== 0) return 0;
        const bytes = new TextEncoder().encode(xhr.responseText || "");
        const n = Math.min(bytes.length, outSize - 1);
        HEAPU8.set(bytes.subarray(0, n), out);
        out[n] = 0;
        return n;
    } catch (e) { return 0; }
});
EM_JS(void, webStoreSession, (const char *json), {
    try { localStorage.setItem('tetorisu_session', UTF8ToString(json)); } catch (e) {}
});
EM_JS(int, webLoadSession, (char *out, int outSize), {
    try {
        const s = localStorage.getItem('tetorisu_session');
        if (!s) return 0;
        const bytes = new TextEncoder().encode(s);
        const n = Math.min(bytes.length, outSize - 1);
        HEAPU8.set(bytes.subarray(0, n), out);
        out[n] = 0;
        return n;
    } catch (e) { return 0; }
});
EM_JS(void, webClearSession, (void), {
    try { localStorage.removeItem('tetorisu_session'); } catch (e) {}
});
#else
#if defined(TETORISU_HAVE_CURL)
#if defined(__has_include)
#if __has_include(<curl/curl.h>)
#include <curl/curl.h>
#define TETORISU_CURL_HEADER 1
#endif
#endif
#ifndef TETORISU_CURL_HEADER
typedef void CURL;
typedef int CURLcode;
struct curl_slist { char *data; struct curl_slist *next; };
extern CURL *curl_easy_init(void);
extern CURLcode curl_easy_setopt(CURL *handle, int option, ...);
extern CURLcode curl_easy_perform(CURL *handle);
extern CURLcode curl_easy_getinfo(CURL *handle, int info, ...);
extern void curl_easy_cleanup(CURL *handle);
extern struct curl_slist *curl_slist_append(struct curl_slist *list, const char *data);
extern void curl_slist_free_all(struct curl_slist *list);
#define CURLE_OK 0
#define CURLOPT_WRITEDATA 10001
#define CURLOPT_URL 10002
#define CURLOPT_POSTFIELDS 10015
#define CURLOPT_TIMEOUT 13
#define CURLOPT_NOSIGNAL 99
#define CURLOPT_HTTPHEADER 10023
#define CURLOPT_CUSTOMREQUEST 10036
#define CURLOPT_WRITEFUNCTION 20011
#define CURLINFO_RESPONSE_CODE 0x200002
#endif
#endif
#endif
typedef struct RespBuf {
    char *data;
    size_t size;
    size_t len;
} RespBuf;
static size_t writeCb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    RespBuf *buf = (RespBuf *)userdata;
    size_t total = size * nmemb;
    if (buf->len + total >= buf->size) total = buf->size - 1 - buf->len;
    if (total > 0) memcpy(buf->data + buf->len, ptr, total);
    buf->len += total;
    buf->data[buf->len] = '\0';
    return size * nmemb;
}
static int curlTransport(const HttpRequest *req, char *respBody, size_t respSize, long *statusOut) {
#if defined(TETORISU_HAVE_CURL) && !defined(WEB_BUILD)
    CURL *curl = curl_easy_init();
    if (curl == NULL) return -1;
    struct curl_slist *headers = NULL;
    if (req->headers != NULL) {
        const char *p = req->headers;
        while (*p) {
            const char *nl = strchr(p, '\n');
            size_t len = nl ? (size_t)(nl - p) : strlen(p);
            if (len > 0) {
                char line[512];
                if (len >= sizeof(line)) len = sizeof(line) - 1;
                memcpy(line, p, len);
                line[len] = '\0';
                headers = curl_slist_append(headers, line);
            }
            if (!nl) break;
            p = nl + 1;
        }
    }
    RespBuf buf = { respBody, respSize, 0 };
    respBody[0] = '\0';
    curl_easy_setopt(curl, CURLOPT_URL, req->url);
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, req->method);
    if (headers != NULL) curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    if (req->body != NULL) curl_easy_setopt(curl, CURLOPT_POSTFIELDS, req->body);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    CURLcode rc = curl_easy_perform(curl);
    long code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    if (headers != NULL) curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) return -1;
    *statusOut = code;
    return 0;
#else
    (void)req; (void)respBody; (void)respSize; (void)statusOut;
    return -1;
#endif
}
static HttpTransportFn g_transport = NULL;
void profileSetTransport(HttpTransportFn fn) { g_transport = fn; }
static int defaultTransport(const HttpRequest *req, char *respBody, size_t respSize, long *statusOut) {
#ifdef WEB_BUILD
    return webHttp(req->method, req->url, req->headers ? req->headers : "",
                   req->body ? req->body : "", respBody, (int)respSize);
#else
    return curlTransport(req, respBody, respSize, statusOut);
#endif
}
int httpRequest(const HttpRequest *req, char *respBody, size_t respSize, long *statusOut) {
    HttpTransportFn fn = g_transport != NULL ? g_transport : defaultTransport;
    return fn(req, respBody, respSize, statusOut);
}
static const char *skipWs(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}
static const char *findKey(const char *json, const char *key) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return NULL;
    p = skipWs(p + strlen(pat));
    if (*p != ':') return NULL;
    return skipWs(p + 1);
}
bool jsonGetString(const char *json, const char *key, char *out, size_t outSize) {
    if (outSize == 0) return false;
    const char *p = findKey(json, key);
    if (!p || *p != '"') { out[0] = '\0'; return false; }
    p++;
    size_t n = 0;
    while (*p && *p != '"') {
        char c = *p;
        if (c == '\\' && p[1]) { p++; c = *p; }
        if (n + 1 < outSize) out[n++] = c;
        p++;
    }
    if (*p != '"') { out[0] = '\0'; return false; }
    out[n] = '\0';
    return true;
}
bool jsonGetInt(const char *json, const char *key, long *out) {
    const char *p = findKey(json, key);
    if (!p) return false;
    char *end;
    long v = strtol(p, &end, 10);
    if (end == p) return false;
    *out = v;
    return true;
}
static const char *firstObject(const char *json) {
    const char *p = skipWs(json);
    if (*p == '[') p = skipWs(p + 1);
    if (*p != '{') return NULL;
    return p;
}
bool parseAuthJson(const char *json, Session *session) {
    memset(session, 0, sizeof(*session));
    if (!jsonGetString(json, "access_token", session->accessToken, sizeof(session->accessToken))) return false;
    if (!jsonGetString(json, "refresh_token", session->refreshToken, sizeof(session->refreshToken))) return false;
    const char *user = strstr(json, "\"user\"");
    if (!user) return false;
    if (!jsonGetString(user, "id", session->userId, sizeof(session->userId))) return false;
    jsonGetString(user, "email", session->email, sizeof(session->email));
    session->valid = session->accessToken[0] != '\0' && session->userId[0] != '\0';
    return session->valid;
}
bool parseProfileJson(const char *json, Profile *profile) {
    const char *p = firstObject(json);
    if (!p) return false;
    char id[PROFILE_ID_MAX];
    char username[PROFILE_USERNAME_MAX];
    if (!jsonGetString(p, "id", id, sizeof(id))) return false;
    if (!jsonGetString(p, "username", username, sizeof(username))) return false;
    long elo = ELO_DEFAULT, wins = 0, losses = 0;
    jsonGetInt(p, "elo", &elo);
    jsonGetInt(p, "wins", &wins);
    jsonGetInt(p, "losses", &losses);
    snprintf(profile->id, sizeof(profile->id), "%s", id);
    snprintf(profile->username, sizeof(profile->username), "%s", username);
    profile->elo = (int)elo;
    profile->wins = (int)wins;
    profile->losses = (int)losses;
    return true;
}
int parseLeaderboardJson(const char *json, LeaderboardEntry *out, int maxEntries) {
    const char *p = skipWs(json);
    if (*p != '[') return -1;
    p = skipWs(p + 1);
    int count = 0;
    while (*p && *p != ']') {
        if (*p == '{') {
            if (count < maxEntries) {
                char username[PROFILE_USERNAME_MAX];
                long elo = 0;
                if (!jsonGetString(p, "username", username, sizeof(username))) return -1;
                jsonGetInt(p, "elo", &elo);
                snprintf(out[count].username, sizeof(out[count].username), "%s", username);
                out[count].elo = (int)elo;
                count++;
            }
            int depth = 1;
            p++;
            while (*p && depth > 0) {
                if (*p == '{') depth++;
                else if (*p == '}') depth--;
                p++;
            }
        } else {
            p++;
        }
        p = skipWs(p);
        if (*p == ',') p = skipWs(p + 1);
    }
    return count;
}
static void jsonEscape(const char *in, char *out, size_t outSize) {
    size_t n = 0;
    for (const char *p = in; *p && n + 7 < outSize; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '"' || c == '\\') {
            out[n++] = '\\';
            out[n++] = (char)c;
        } else if (c < 0x20) {
            n += (size_t)snprintf(out + n, outSize - n, "\\u%04x", c);
        } else {
            out[n++] = (char)c;
        }
    }
    out[n] = '\0';
}
static void urlEncode(const char *in, char *out, size_t outSize) {
    static const char *hex = "0123456789ABCDEF";
    size_t n = 0;
    for (const char *p = in; *p && n + 3 < outSize; p++) {
        unsigned char c = (unsigned char)*p;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out[n++] = (char)c;
        } else {
            out[n++] = '%';
            out[n++] = hex[c >> 4];
            out[n++] = hex[c & 15];
        }
    }
    out[n] = '\0';
}
static bool readTextFile(const char *path, char *out, size_t outSize) {
#ifdef WEB_BUILD
    int n = webFetchText(path, out, (int)outSize);
    return n > 0;
#else
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t n = fread(out, 1, outSize - 1, f);
    out[n] = '\0';
    fclose(f);
    return n > 0;
#endif
}
bool loadNetConfig(NetConfig *cfg, const char *path) {
    memset(cfg, 0, sizeof(*cfg));
    char buf[4096];
    if (!readTextFile(path, buf, sizeof(buf))) return false;
    if (!jsonGetString(buf, "supabaseUrl", cfg->supabaseUrl, sizeof(cfg->supabaseUrl))) return false;
    if (!jsonGetString(buf, "supabaseAnonKey", cfg->anonKey, sizeof(cfg->anonKey))) return false;
    size_t len = strlen(cfg->supabaseUrl);
    while (len > 0 && cfg->supabaseUrl[len - 1] == '/') cfg->supabaseUrl[--len] = '\0';
    cfg->loaded = cfg->supabaseUrl[0] != '\0' && cfg->anonKey[0] != '\0' &&
                  strcmp(cfg->anonKey, "PENDING_REAL_ANON_JWT") != 0;
    return true;
}
void accountLoadConfig(AccountState *account) {
    loadNetConfig(&account->config, CONFIG_FILE);
    if (!account->config.loaded && TETORISU_SUPABASE_ANON_KEY[0] != '\0') {
        snprintf(account->config.supabaseUrl, sizeof(account->config.supabaseUrl), "%s", TETORISU_SUPABASE_URL);
        snprintf(account->config.anonKey, sizeof(account->config.anonKey), "%s", TETORISU_SUPABASE_ANON_KEY);
        size_t len = strlen(account->config.supabaseUrl);
        while (len > 0 && account->config.supabaseUrl[len - 1] == '/')
            account->config.supabaseUrl[--len] = '\0';
        account->config.loaded = account->config.supabaseUrl[0] != '\0' &&
                                 account->config.anonKey[0] != '\0';
    }
}
bool saveSessionFile(const Session *session, const char *path) {
    char tmp[320];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return false;
    fprintf(f, "access_token=%s\nrefresh_token=%s\nuser_id=%s\nemail=%s\nguest=%d\nguest_name=%s\n",
            session->accessToken, session->refreshToken, session->userId, session->email,
            session->guest ? 1 : 0, session->guestName);
    fclose(f);
#ifndef WEB_BUILD
    chmod(tmp, 0600);
#endif
    if (rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}
bool loadSessionFile(Session *session, const char *path) {
    memset(session, 0, sizeof(*session));
    FILE *f = fopen(path, "r");
    if (!f) return false;
    char line[2200];
    while (fgets(line, sizeof(line), f)) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *val = eq + 1;
        if (strcmp(line, "access_token") == 0) snprintf(session->accessToken, sizeof(session->accessToken), "%s", val);
        else if (strcmp(line, "refresh_token") == 0) snprintf(session->refreshToken, sizeof(session->refreshToken), "%s", val);
        else if (strcmp(line, "user_id") == 0) snprintf(session->userId, sizeof(session->userId), "%s", val);
        else if (strcmp(line, "email") == 0) snprintf(session->email, sizeof(session->email), "%s", val);
        else if (strcmp(line, "guest") == 0) session->guest = atoi(val) != 0;
        else if (strcmp(line, "guest_name") == 0) snprintf(session->guestName, sizeof(session->guestName), "%s", val);
    }
    fclose(f);
    session->valid = session->accessToken[0] != '\0' && session->userId[0] != '\0';
    return session->valid;
}
void sessionToJson(const Session *session, char *out, size_t outSize) {
    char at[PROFILE_TOKEN_MAX * 2], rt[PROFILE_TOKEN_MAX * 2], id[PROFILE_ID_MAX * 2], em[PROFILE_EMAIL_MAX * 2];
    jsonEscape(session->accessToken, at, sizeof(at));
    jsonEscape(session->refreshToken, rt, sizeof(rt));
    jsonEscape(session->userId, id, sizeof(id));
    jsonEscape(session->email, em, sizeof(em));
    char gn[PROFILE_USERNAME_MAX * 2];
    jsonEscape(session->guestName, gn, sizeof(gn));
    snprintf(out, outSize, "{\"access_token\":\"%s\",\"refresh_token\":\"%s\",\"user_id\":\"%s\",\"email\":\"%s\",\"guest\":%s,\"guest_name\":\"%s\"}",
             at, rt, id, em, session->guest ? "true" : "false", gn);
}
bool sessionFromJson(const char *json, Session *session) {
    memset(session, 0, sizeof(*session));
    if (!jsonGetString(json, "access_token", session->accessToken, sizeof(session->accessToken))) return false;
    if (!jsonGetString(json, "refresh_token", session->refreshToken, sizeof(session->refreshToken))) return false;
    if (!jsonGetString(json, "user_id", session->userId, sizeof(session->userId))) return false;
    jsonGetString(json, "email", session->email, sizeof(session->email));
    const char *gp = strstr(json, "\"guest\":");
    session->guest = gp != NULL && strncmp(gp + 8, "true", 4) == 0;
    jsonGetString(json, "guest_name", session->guestName, sizeof(session->guestName));
    session->valid = session->accessToken[0] != '\0' && session->userId[0] != '\0';
    return session->valid;
}
bool isGuestId(const char *id) {
    return id != NULL && strncmp(id, "guest-", 6) == 0;
}
int accountLoginGuest(AccountState *a) {
    Session *s = &a->session;
    memset(s, 0, sizeof(*s));
    unsigned int r1 = (unsigned int)rand();
    unsigned int r2 = (unsigned int)rand();
    snprintf(s->userId, sizeof(s->userId), "guest-%08x%04x", r1, r2 & 0xffff);
    snprintf(s->accessToken, sizeof(s->accessToken), "%s", s->userId);
    snprintf(s->refreshToken, sizeof(s->refreshToken), "%s", s->userId);
    s->guest = true;
    s->valid = true;
    snprintf(s->guestName, sizeof(s->guestName), "Guest-%04X", (unsigned)(r2 % 65536));
    snprintf(a->profile.id, sizeof(a->profile.id), "%s", s->userId);
    snprintf(a->profile.username, sizeof(a->profile.username), "%s", s->guestName);
    a->profile.elo = ELO_DEFAULT;
    a->profile.wins = 0;
    a->profile.losses = 0;
    a->profileLoaded = true;
    accountSaveSession(a);
    snprintf(a->statusMsg, sizeof(a->statusMsg), "playing as %s", s->guestName);
    return 0;
}
void accountSaveSession(AccountState *a) {
    if (!a->session.valid) return;
#ifdef WEB_BUILD
    char json[PROFILE_TOKEN_MAX * 4 + 256];
    sessionToJson(&a->session, json, sizeof(json));
    webStoreSession(json);
#else
    saveSessionFile(&a->session, SESSION_FILE);
#endif
}
void accountRestoreSession(AccountState *a) {
    memset(&a->session, 0, sizeof(a->session));
#ifdef WEB_BUILD
    char json[PROFILE_TOKEN_MAX * 4 + 256];
    int n = webLoadSession(json, (int)sizeof(json));
    if (n > 0) sessionFromJson(json, &a->session);
#else
    loadSessionFile(&a->session, SESSION_FILE);
#endif
    if (a->session.valid && a->session.guest) {
        snprintf(a->profile.id, sizeof(a->profile.id), "%s", a->session.userId);
        snprintf(a->profile.username, sizeof(a->profile.username), "%s",
                 a->session.guestName[0] ? a->session.guestName : "Guest");
        a->profile.elo = ELO_DEFAULT;
        a->profileLoaded = true;
    }
}
void accountClearSession(AccountState *a) {
    memset(&a->session, 0, sizeof(a->session));
    memset(&a->profile, 0, sizeof(a->profile));
    a->profile.elo = ELO_DEFAULT;
    a->profileLoaded = false;
    a->leaderboardCount = 0;
#ifdef WEB_BUILD
    webClearSession();
#else
    remove(SESSION_FILE);
#endif
}
void sanitizeUsername(const char *email, char *out, size_t outSize) {
    if (outSize == 0) return;
    char prefix[PROFILE_EMAIL_MAX];
    size_t n = 0;
    for (const char *p = email; *p && *p != '@' && n + 1 < sizeof(prefix); p++) prefix[n++] = *p;
    prefix[n] = '\0';
    size_t m = 0;
    for (size_t i = 0; prefix[i] && m + 1 < outSize; i++) {
        char c = prefix[i];
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') out[m++] = c;
        else if (c >= 'A' && c <= 'Z') out[m++] = (char)(c - 'A' + 'a');
    }
    if (m == 0) {
        snprintf(out, outSize, "player");
        return;
    }
    while (m < 3 && m + 1 < outSize) out[m++] = '0';
    if (m > 16) m = 16;
    out[m] = '\0';
}
void uniquifyUsername(const char *base, int attempt, char *out, size_t outSize) {
    if (outSize == 0) return;
    size_t maxLen = outSize - 1;
    if (attempt <= 0) {
        snprintf(out, outSize, "%s", base);
        if (strlen(out) > 16) out[16] = '\0';
        return;
    }
    char digits[12];
    snprintf(digits, sizeof(digits), "%d", attempt);
    size_t dlen = strlen(digits);
    if (dlen > maxLen) dlen = maxLen;
    size_t keep = maxLen - dlen;
    size_t baseLen = strlen(base);
    if (baseLen > keep) baseLen = keep;
    if (baseLen > 16) baseLen = 16;
    memcpy(out, base, baseLen);
    memcpy(out + baseLen, digits, dlen);
    out[baseLen + dlen] = '\0';
}
int eloNewRating(int rating, int opponentRating, double score, int k) {
    double expected = 1.0 / (1.0 + pow(10.0, (opponentRating - rating) / 400.0));
    return (int)lround(rating + k * (score - expected));
}
AccountState *createAccountState(void) {
    AccountState *a = calloc(1, sizeof(AccountState));
    a->profile.elo = ELO_DEFAULT;
    return a;
}
void freeAccountState(AccountState *a) {
    free(a);
}
static void baseHeaders(const AccountState *a, char *out, size_t outSize) {
    if (a->session.accessToken[0]) {
        snprintf(out, outSize, "apikey: %s\nAuthorization: Bearer %s\nAccept: application/json",
                 a->config.anonKey, a->session.accessToken);
    } else {
        snprintf(out, outSize, "apikey: %s\nAccept: application/json", a->config.anonKey);
    }
}
static int supabaseRequest(const AccountState *a, const char *method, const char *url,
                           const char *extraHeaders, const char *body,
                           char *resp, size_t respSize, long *status) {
    char headers[4096];
    baseHeaders(a, headers, sizeof(headers));
    if (extraHeaders != NULL && extraHeaders[0] != '\0') {
        size_t len = strlen(headers);
        snprintf(headers + len, sizeof(headers) - len, "\n%s", extraHeaders);
    }
    HttpRequest req = { method, url, headers, body };
    return httpRequest(&req, resp, respSize, status);
}
static int authRequest(AccountState *a, const char *endpoint, const char *email, const char *password, bool requireTokens) {
    if (!a->config.loaded) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "data/config.json missing or anon key pending");
        return 2;
    }
    char escEmail[PROFILE_EMAIL_MAX * 2], escPass[256];
    jsonEscape(email, escEmail, sizeof(escEmail));
    jsonEscape(password, escPass, sizeof(escPass));
    char body[1024];
    snprintf(body, sizeof(body), "{\"email\":\"%s\",\"password\":\"%s\"}", escEmail, escPass);
    char url[PROFILE_URL_MAX + 64];
    snprintf(url, sizeof(url), "%s%s", a->config.supabaseUrl, endpoint);
    char resp[8192];
    long status = 0;
    if (supabaseRequest(a, "POST", url, "Content-Type: application/json", body, resp, sizeof(resp), &status) != 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
        return 1;
    }
    if (status < 200 || status >= 300) {
        char msg[128];
        if (jsonGetString(resp, "error_description", msg, sizeof(msg)) ||
            jsonGetString(resp, "msg", msg, sizeof(msg)) ||
            jsonGetString(resp, "message", msg, sizeof(msg))) {
            snprintf(a->statusMsg, sizeof(a->statusMsg), "%s", msg);
        } else {
            snprintf(a->statusMsg, sizeof(a->statusMsg), "auth failed (HTTP %ld)", status);
        }
        return 3;
    }
    Session s;
    if (!parseAuthJson(resp, &s)) {
        if (requireTokens) {
            snprintf(a->statusMsg, sizeof(a->statusMsg), "no session in response");
            return 3;
        }
        snprintf(a->statusMsg, sizeof(a->statusMsg), "sign up ok - confirm your email, then log in");
        return 0;
    }
    a->session = s;
    accountSaveSession(a);
    return 0;
}
int accountLogin(AccountState *a, const char *email, const char *password) {
    return authRequest(a, "/auth/v1/token?grant_type=password", email, password, true);
}
int accountSignup(AccountState *a, const char *email, const char *password) {
    return authRequest(a, "/auth/v1/signup", email, password, false);
}
static int extractErrorMsg(const char *resp, char *out, size_t outSize, long status) {
    char msg[128];
    if (jsonGetString(resp, "error_description", msg, sizeof(msg)) ||
        jsonGetString(resp, "msg", msg, sizeof(msg)) ||
        jsonGetString(resp, "message", msg, sizeof(msg))) {
        snprintf(out, outSize, "%s", msg);
    } else {
        snprintf(out, outSize, "request failed (HTTP %ld)", status);
    }
    return 0;
}
int accountSendOtp(AccountState *a, const char *email) {
    if (!a->config.loaded) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "data/config.json missing or anon key pending");
        return 2;
    }
    char escEmail[PROFILE_EMAIL_MAX * 2];
    jsonEscape(email, escEmail, sizeof(escEmail));
    char body[512];
    snprintf(body, sizeof(body), "{\"email\":\"%s\",\"type\":\"email\"}", escEmail);
    char url[PROFILE_URL_MAX + 64];
    snprintf(url, sizeof(url), "%s/auth/v1/otp", a->config.supabaseUrl);
    char resp[2048];
    long status = 0;
    if (supabaseRequest(a, "POST", url, "Content-Type: application/json", body, resp, sizeof(resp), &status) != 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
        return 1;
    }
    if (status < 200 || status >= 300) {
        extractErrorMsg(resp, a->statusMsg, sizeof(a->statusMsg), status);
        return 3;
    }
    snprintf(a->statusMsg, sizeof(a->statusMsg), "code sent - check your email");
    return 0;
}
int accountVerifyOtp(AccountState *a, const char *email, const char *code) {
    if (!a->config.loaded) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "data/config.json missing or anon key pending");
        return 2;
    }
    char escEmail[PROFILE_EMAIL_MAX * 2], escCode[32];
    jsonEscape(email, escEmail, sizeof(escEmail));
    jsonEscape(code, escCode, sizeof(escCode));
    char body[640];
    snprintf(body, sizeof(body), "{\"type\":\"email\",\"email\":\"%s\",\"token\":\"%s\"}", escEmail, escCode);
    char url[PROFILE_URL_MAX + 64];
    snprintf(url, sizeof(url), "%s/auth/v1/verify", a->config.supabaseUrl);
    char resp[8192];
    long status = 0;
    if (supabaseRequest(a, "POST", url, "Content-Type: application/json", body, resp, sizeof(resp), &status) != 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
        return 1;
    }
    if (status < 200 || status >= 300) {
        extractErrorMsg(resp, a->statusMsg, sizeof(a->statusMsg), status);
        return 3;
    }
    Session s;
    if (!parseAuthJson(resp, &s)) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "no session in response");
        return 3;
    }
    a->session = s;
    accountSaveSession(a);
    return 0;
}
int accountFetchProfile(AccountState *a) {
    if (!a->config.loaded) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "data/config.json missing or anon key pending");
        return 2;
    }
    if (!a->session.valid) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "not logged in");
        return 3;
    }
    char url[PROFILE_URL_MAX + PROFILE_ID_MAX * 3 + 128];
    char encId[PROFILE_ID_MAX * 3];
    urlEncode(a->session.userId, encId, sizeof(encId));
    snprintf(url, sizeof(url), "%s/rest/v1/profiles?id=eq.%s&select=id,username,elo,wins,losses",
             a->config.supabaseUrl, encId);
    char resp[8192];
    long status = 0;
    if (supabaseRequest(a, "GET", url, NULL, NULL, resp, sizeof(resp), &status) != 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
        return 1;
    }
    if (status == 401 || status == 403) {
        accountClearSession(a);
        snprintf(a->statusMsg, sizeof(a->statusMsg), "session expired, log in again");
        return 3;
    }
    if (status < 200 || status >= 300) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "profile fetch failed (HTTP %ld)", status);
        return 3;
    }
    Profile p;
    if (parseProfileJson(resp, &p)) {
        a->profile = p;
        a->profileLoaded = true;
        a->statusMsg[0] = '\0';
        return 0;
    }
    if (strchr(resp, '{') == NULL) {
        char base[PROFILE_USERNAME_MAX];
        sanitizeUsername(a->session.email[0] ? a->session.email : "player@x", base, sizeof(base));
        char createUrl[PROFILE_URL_MAX + 32];
        snprintf(createUrl, sizeof(createUrl), "%s/rest/v1/profiles", a->config.supabaseUrl);
        for (int attempt = 0; attempt < 20; attempt++) {
            char username[PROFILE_USERNAME_MAX];
            uniquifyUsername(base, attempt, username, sizeof(username));
            char escId[PROFILE_ID_MAX * 2];
            jsonEscape(a->session.userId, escId, sizeof(escId));
            char body[512];
            snprintf(body, sizeof(body), "{\"id\":\"%s\",\"username\":\"%s\"}", escId, username);
            char cresp[8192];
            long cstatus = 0;
            if (supabaseRequest(a, "POST", createUrl, "Content-Type: application/json\nPrefer: return=representation",
                                body, cresp, sizeof(cresp), &cstatus) != 0) {
                snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
                return 1;
            }
            if (cstatus == 409 || cstatus == 400) continue;
            if (cstatus >= 200 && cstatus < 300 && parseProfileJson(cresp, &p)) {
                a->profile = p;
                a->profileLoaded = true;
                a->statusMsg[0] = '\0';
                return 0;
            }
            snprintf(a->statusMsg, sizeof(a->statusMsg), "profile create failed (HTTP %ld)", cstatus);
            return 3;
        }
        snprintf(a->statusMsg, sizeof(a->statusMsg), "could not claim a username");
        return 3;
    }
    snprintf(a->statusMsg, sizeof(a->statusMsg), "profile parse failed");
    return 3;
}
int accountUpdateUsername(AccountState *a, const char *username) {
    if (!a->config.loaded || !a->session.valid || !a->profileLoaded) return 3;
    char clean[PROFILE_USERNAME_MAX];
    sanitizeUsername(username, clean, sizeof(clean));
    if (strlen(clean) < 3) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "username must be 3-16 chars");
        return 4;
    }
    if (a->session.guest) {
        snprintf(a->profile.username, sizeof(a->profile.username), "%s", clean);
        snprintf(a->session.guestName, sizeof(a->session.guestName), "%s", clean);
        accountSaveSession(a);
        snprintf(a->statusMsg, sizeof(a->statusMsg), "username saved");
        return 0;
    }
    char body[256];
    snprintf(body, sizeof(body), "{\"username\":\"%s\"}", clean);
    char url[PROFILE_URL_MAX + PROFILE_ID_MAX * 3 + 128];
    char encId[PROFILE_ID_MAX * 3];
    urlEncode(a->session.userId, encId, sizeof(encId));
    snprintf(url, sizeof(url), "%s/rest/v1/profiles?id=eq.%s", a->config.supabaseUrl, encId);
    char resp[2048];
    long status = 0;
    if (supabaseRequest(a, "PATCH", url, "Content-Type: application/json\nPrefer: return=representation",
                        body, resp, sizeof(resp), &status) != 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
        return 1;
    }
    if (status == 409) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "username already taken");
        return 4;
    }
    if (status < 200 || status >= 300) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "rename failed (HTTP %ld)", status);
        return 3;
    }
    snprintf(a->profile.username, sizeof(a->profile.username), "%s", clean);
    snprintf(a->statusMsg, sizeof(a->statusMsg), "username saved");
    return 0;
}
int accountFetchLeaderboard(AccountState *a) {
    if (!a->config.loaded) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "data/config.json missing or anon key pending");
        return 2;
    }
    char url[PROFILE_URL_MAX + PROFILE_ID_MAX * 3 + 128];
    snprintf(url, sizeof(url), "%s/rest/v1/profiles?select=username,elo&order=elo.desc&limit=%d",
             a->config.supabaseUrl, LEADERBOARD_MAX);
    char resp[16384];
    long status = 0;
    if (supabaseRequest(a, "GET", url, NULL, NULL, resp, sizeof(resp), &status) != 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
        return 1;
    }
    if (status < 200 || status >= 300) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "leaderboard fetch failed (HTTP %ld)", status);
        return 3;
    }
    int n = parseLeaderboardJson(resp, a->leaderboard, LEADERBOARD_MAX);
    if (n < 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "leaderboard parse failed");
        return 3;
    }
    a->leaderboardCount = n;
    return 0;
}
int accountReportMatchResult(AccountState *a, const char *opponentId, bool won) {
    if (a->session.guest || isGuestId(opponentId)) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "guest match - no elo");
        return 0;
    }
    if (!a->config.loaded || !a->session.valid || !a->profileLoaded ||
        opponentId == NULL || opponentId[0] == '\0') return 3;
    char url[PROFILE_URL_MAX + PROFILE_ID_MAX * 3 + 128];
    char encOpp[PROFILE_ID_MAX * 3];
    char encId[PROFILE_ID_MAX * 3];
    urlEncode(opponentId, encOpp, sizeof(encOpp));
    urlEncode(a->session.userId, encId, sizeof(encId));
    snprintf(url, sizeof(url), "%s/rest/v1/profiles?id=eq.%s&select=id,username,elo,wins,losses",
             a->config.supabaseUrl, encOpp);
    char resp[8192];
    long status = 0;
    if (supabaseRequest(a, "GET", url, NULL, NULL, resp, sizeof(resp), &status) != 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
        return 1;
    }
    Profile opp;
    if (status < 200 || status >= 300 || !parseProfileJson(resp, &opp)) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "opponent profile not found");
        return 3;
    }
    int selfElo = a->profile.elo;
    int oppElo = opp.elo;
    const char *winnerId = won ? a->session.userId : opponentId;
    int newSelf = eloNewRating(selfElo, oppElo, won ? 1.0 : 0.0, ELO_K);
    int newOpp = eloNewRating(oppElo, selfElo, won ? 0.0 : 1.0, ELO_K);
    char escSelf[PROFILE_ID_MAX * 2], escOppBody[PROFILE_ID_MAX * 2], escWin[PROFILE_ID_MAX * 2];
    jsonEscape(a->session.userId, escSelf, sizeof(escSelf));
    jsonEscape(opponentId, escOppBody, sizeof(escOppBody));
    jsonEscape(winnerId, escWin, sizeof(escWin));
    char body[768];
    snprintf(body, sizeof(body), "{\"a\":\"%s\",\"b\":\"%s\",\"winner\":\"%s\",\"a_elo\":%d,\"b_elo\":%d}",
             escSelf, escOppBody, escWin, selfElo, oppElo);
    char matchUrl[PROFILE_URL_MAX + 32];
    snprintf(matchUrl, sizeof(matchUrl), "%s/rest/v1/matches", a->config.supabaseUrl);
    char mresp[2048];
    long mstatus = 0;
    if (supabaseRequest(a, "POST", matchUrl, "Content-Type: application/json\nPrefer: return=minimal",
                        body, mresp, sizeof(mresp), &mstatus) != 0) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "network error");
        return 1;
    }
    if (mstatus < 200 || mstatus >= 300) {
        snprintf(a->statusMsg, sizeof(a->statusMsg), "match insert failed (HTTP %ld)", mstatus);
        return 3;
    }
    char pbody[256];
    char presp[2048];
    long pstatus = 0;
    snprintf(pbody, sizeof(pbody), "{\"elo\":%d,\"wins\":%d,\"losses\":%d}",
             newSelf, a->profile.wins + (won ? 1 : 0), a->profile.losses + (won ? 0 : 1));
    snprintf(url, sizeof(url), "%s/rest/v1/profiles?id=eq.%s", a->config.supabaseUrl, encId);
    supabaseRequest(a, "PATCH", url, "Content-Type: application/json\nPrefer: return=minimal",
                    pbody, presp, sizeof(presp), &pstatus);
    snprintf(pbody, sizeof(pbody), "{\"elo\":%d,\"wins\":%d,\"losses\":%d}",
             newOpp, opp.wins + (won ? 0 : 1), opp.losses + (won ? 1 : 0));
    snprintf(url, sizeof(url), "%s/rest/v1/profiles?id=eq.%s", a->config.supabaseUrl, encOpp);
    supabaseRequest(a, "PATCH", url, "Content-Type: application/json\nPrefer: return=minimal",
                    pbody, presp, sizeof(presp), &pstatus);
    a->profile.elo = newSelf;
    if (won) a->profile.wins++;
    else a->profile.losses++;
    snprintf(a->statusMsg, sizeof(a->statusMsg), "%s recorded: elo %d -> %d",
             won ? "win" : "loss", selfElo, newSelf);
    return 0;
}
