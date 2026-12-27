#include "test.h"
#include "net/profile.h"
#include "net/network.h"
#include "model/gameState.h"
#include "view/menu.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
static char g_bodies[24][1024];
static char g_methods[24][16];
static char g_urls[24][1024];
static char g_headers[24][1024];
static int g_callCount;
static int g_failNext;
static bool bodiesContain(const char *needle) {
    for (int i = 0; i < g_callCount && i < 24; i++)
        if (strstr(g_bodies[i], needle)) return true;
    return false;
}
static int mockTransport(const HttpRequest *req, char *resp, size_t respSize, long *status) {
    if (g_callCount < 24) {
        snprintf(g_methods[g_callCount], sizeof(g_methods[0]), "%s", req->method);
        snprintf(g_urls[g_callCount], sizeof(g_urls[0]), "%s", req->url);
        snprintf(g_headers[g_callCount], sizeof(g_headers[0]), "%s", req->headers ? req->headers : "");
        snprintf(g_bodies[g_callCount], sizeof(g_bodies[0]), "%s", req->body ? req->body : "");
    }
    g_callCount++;
    if (g_failNext) { g_failNext = 0; return -1; }
    if (strstr(req->url, "/auth/v1/token")) {
        if (strstr(req->body, "\"password\":\"wrong\"")) {
            *status = 400;
            snprintf(resp, respSize, "{\"error_code\":\"invalid_grant\",\"error_description\":\"Invalid login credentials\"}");
            return 0;
        }
        *status = 200;
        snprintf(resp, respSize, "{\"access_token\":\"AT\",\"refresh_token\":\"RT\",\"user\":{\"id\":\"uid-self\",\"email\":\"neo@matrix.io\"}}");
        return 0;
    }
    if (strstr(req->url, "/auth/v1/signup") && strstr(req->body, "\"email\":\"confirm@")) {
        // email confirmation on: Supabase answers with the bare user, no session
        *status = 200;
        snprintf(resp, respSize, "{\"id\":\"uid-pending\",\"email\":\"confirm@matrix.io\",\"confirmation_sent_at\":\"2026-12-27T00:00:00Z\"}");
        return 0;
    }
    if (strstr(req->url, "/auth/v1/signup") && strstr(req->body, "\"email\":\"weak@")) {
        *status = 422;
        snprintf(resp, respSize, "{\"code\":422,\"error_code\":\"weak_password\",\"msg\":\"Password should be at least 6 characters.\"}");
        return 0;
    }
    if (strstr(req->url, "/auth/v1/signup")) {
        *status = 200;
        snprintf(resp, respSize, "{\"access_token\":\"AT2\",\"refresh_token\":\"RT2\",\"user\":{\"id\":\"uid-new\",\"email\":\"new@matrix.io\"}}");
        return 0;
    }
    if (strstr(req->url, "/rest/v1/profiles?select=username,elo")) {
        *status = 200;
        snprintf(resp, respSize, "[{\"username\":\"alice\",\"elo\":1500},{\"username\":\"bob\",\"elo\":1200}]");
        return 0;
    }
    if (strstr(req->url, "/rest/v1/profiles") && strcmp(req->method, "GET") == 0) {
        if (strstr(req->url, "id=eq.uid-new")) {
            *status = 200;
            snprintf(resp, respSize, "[]");
        } else if (strstr(req->url, "id=eq.uid-self")) {
            *status = 200;
            snprintf(resp, respSize, "[{\"id\":\"uid-self\",\"username\":\"neo\",\"elo\":1000,\"wins\":3,\"losses\":1}]");
        } else {
            *status = 200;
            snprintf(resp, respSize, "[{\"id\":\"uid-opp\",\"username\":\"smith\",\"elo\":1000,\"wins\":0,\"losses\":0}]");
        }
        return 0;
    }
    if (strstr(req->url, "/rest/v1/profiles") && strcmp(req->method, "POST") == 0) {
        if (strstr(req->body, "\"username\":\"new\"")) {
            *status = 409;
            snprintf(resp, respSize, "{\"code\":\"23505\",\"message\":\"duplicate key\"}");
            return 0;
        }
        *status = 201;
        snprintf(resp, respSize, "[{\"id\":\"uid-new\",\"username\":\"new1\",\"elo\":1000,\"wins\":0,\"losses\":0}]");
        return 0;
    }
    if (strstr(req->url, "/rest/v1/profiles") && strcmp(req->method, "PATCH") == 0) {
        *status = 204;
        resp[0] = '\0';
        return 0;
    }
    if (strstr(req->url, "/rest/v1/matches")) {
        *status = 201;
        resp[0] = '\0';
        return 0;
    }
    *status = 404;
    resp[0] = '\0';
    return 0;
}
static AccountState *mockAccount(void) {
    AccountState *a = createAccountState();
    snprintf(a->config.supabaseUrl, sizeof(a->config.supabaseUrl), "https://example.supabase.co");
    snprintf(a->config.anonKey, sizeof(a->config.anonKey), "anon-key");
    a->config.loaded = true;
    return a;
}
void test_elo_literal_values(void) {
    CHECK(eloNewRating(1000, 1000, 1.0, 32) == 1016);
    CHECK(eloNewRating(1000, 1000, 0.0, 32) == 984);
    CHECK(eloNewRating(1000, 1000, 0.5, 32) == 1000);
    CHECK(eloNewRating(1200, 800, 1.0, 32) == 1203);
    CHECK(eloNewRating(800, 1200, 0.0, 32) == 797);
}
void test_username_sanitize_and_uniquify(void) {
    char out[PROFILE_USERNAME_MAX];
    sanitizeUsername("John.Doe99@example.com", out, sizeof(out));
    CHECK(strcmp(out, "johndoe99") == 0);
    sanitizeUsername("ab@x.com", out, sizeof(out));
    CHECK(strcmp(out, "ab0") == 0);
    sanitizeUsername("@x.com", out, sizeof(out));
    CHECK(strcmp(out, "player") == 0);
    sanitizeUsername("verylongprefixname123@x.com", out, sizeof(out));
    CHECK(strcmp(out, "verylongprefixna") == 0);
    CHECK(strlen(out) == 16);
    sanitizeUsername("A_B-c@x.com", out, sizeof(out));
    CHECK(strcmp(out, "a_bc") == 0);
    uniquifyUsername("johndoe99", 0, out, sizeof(out));
    CHECK(strcmp(out, "johndoe99") == 0);
    uniquifyUsername("johndoe99", 3, out, sizeof(out));
    CHECK(strcmp(out, "johndoe993") == 0);
    uniquifyUsername("aaaaaaaaaaaaaaaa", 1, out, sizeof(out));
    CHECK(strcmp(out, "aaaaaaaaaaaaaaa1") == 0);
    CHECK(strlen(out) == 16);
}
void test_session_round_trip(void) {
    Session s;
    memset(&s, 0, sizeof(s));
    snprintf(s.accessToken, sizeof(s.accessToken), "AT.123-_");
    snprintf(s.refreshToken, sizeof(s.refreshToken), "RT.456");
    snprintf(s.userId, sizeof(s.userId), "uid-1");
    snprintf(s.email, sizeof(s.email), "a@b.c");
    s.valid = true;
    CHECK(saveSessionFile(&s, "/tmp/test_session.txt"));
    Session s2;
    CHECK(loadSessionFile(&s2, "/tmp/test_session.txt"));
    CHECK(s2.valid);
    CHECK(strcmp(s2.accessToken, s.accessToken) == 0);
    CHECK(strcmp(s2.refreshToken, s.refreshToken) == 0);
    CHECK(strcmp(s2.userId, "uid-1") == 0);
    CHECK(strcmp(s2.email, "a@b.c") == 0);
    Session s3;
    CHECK(!loadSessionFile(&s3, "/tmp/definitely_missing_session.txt"));
    CHECK(!s3.valid);
    char json[8192];
    sessionToJson(&s, json, sizeof(json));
    Session s4;
    CHECK(sessionFromJson(json, &s4));
    CHECK(strcmp(s4.accessToken, s.accessToken) == 0);
    CHECK(strcmp(s4.userId, "uid-1") == 0);
    CHECK(strcmp(s4.email, "a@b.c") == 0);
    Session s5;
    CHECK(!sessionFromJson("{\"foo\":1}", &s5));
}
void test_profile_and_auth_json_parse(void) {
    Profile p;
    CHECK(parseProfileJson("[{\"id\":\"abc-123\",\"username\":\"neo\",\"elo\":1234,\"wins\":5,\"losses\":2}]", &p));
    CHECK(strcmp(p.id, "abc-123") == 0);
    CHECK(strcmp(p.username, "neo") == 0);
    CHECK(p.elo == 1234 && p.wins == 5 && p.losses == 2);
    CHECK(parseProfileJson("{\"id\":\"x\",\"username\":\"y\",\"elo\":1000,\"wins\":0,\"losses\":0}", &p));
    CHECK(strcmp(p.id, "x") == 0);
    CHECK(!parseProfileJson("[]", &p));
    CHECK(!parseProfileJson("{\"nope\":1}", &p));
    Session s;
    CHECK(parseAuthJson("{\"access_token\":\"AT\",\"token_type\":\"bearer\",\"refresh_token\":\"RT\",\"user\":{\"id\":\"uid-9\",\"aud\":\"authenticated\",\"email\":\"z@z.z\"}}", &s));
    CHECK(s.valid);
    CHECK(strcmp(s.accessToken, "AT") == 0);
    CHECK(strcmp(s.refreshToken, "RT") == 0);
    CHECK(strcmp(s.userId, "uid-9") == 0);
    CHECK(strcmp(s.email, "z@z.z") == 0);
    CHECK(!parseAuthJson("{\"error\":\"bad\"}", &s));
}
void test_leaderboard_json_parse(void) {
    LeaderboardEntry lb[LEADERBOARD_MAX];
    int n = parseLeaderboardJson("[{\"username\":\"alice\",\"elo\":1500},{\"username\":\"bob\",\"elo\":1200},{\"username\":\"cid\",\"elo\":900}]", lb, LEADERBOARD_MAX);
    CHECK(n == 3);
    CHECK(strcmp(lb[0].username, "alice") == 0 && lb[0].elo == 1500);
    CHECK(strcmp(lb[1].username, "bob") == 0 && lb[1].elo == 1200);
    CHECK(lb[2].elo == 900);
    CHECK(parseLeaderboardJson("[]", lb, LEADERBOARD_MAX) == 0);
    CHECK(parseLeaderboardJson("{\"x\":1}", lb, LEADERBOARD_MAX) == -1);
}
void test_config_loader(void) {
    FILE *f = fopen("/tmp/test_config.json", "w");
    fprintf(f, "{\n  \"supabaseUrl\": \"https://example.supabase.co/\",\n  \"supabaseAnonKey\": \"KEY123\"\n}\n");
    fclose(f);
    NetConfig cfg;
    CHECK(loadNetConfig(&cfg, "/tmp/test_config.json"));
    CHECK(cfg.loaded);
    CHECK(strcmp(cfg.supabaseUrl, "https://example.supabase.co") == 0);
    CHECK(strcmp(cfg.anonKey, "KEY123") == 0);
    f = fopen("/tmp/test_config_pending.json", "w");
    fprintf(f, "{\"supabaseUrl\":\"https://x.co\",\"supabaseAnonKey\":\"PENDING_REAL_ANON_JWT\"}");
    fclose(f);
    CHECK(loadNetConfig(&cfg, "/tmp/test_config_pending.json"));
    CHECK(!cfg.loaded);
    CHECK(!loadNetConfig(&cfg, "/tmp/definitely_missing_config.json"));
}
void test_mock_login_profile_leaderboard_report(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 0;
    AccountState *a = mockAccount();
    CHECK(accountLogin(a, "neo@matrix.io", "hunter2") == 0);
    CHECK(a->session.valid);
    CHECK(strcmp(a->session.userId, "uid-self") == 0);
    CHECK(strcmp(a->session.email, "neo@matrix.io") == 0);
    CHECK(strstr(g_urls[0], "/auth/v1/token?grant_type=password") != NULL);
    CHECK(strstr(g_bodies[0], "\"email\":\"neo@matrix.io\"") != NULL);
    CHECK(strstr(g_bodies[0], "\"password\":\"hunter2\"") != NULL);
    CHECK(accountFetchProfile(a) == 0);
    CHECK(a->profileLoaded);
    CHECK(strcmp(a->profile.username, "neo") == 0);
    CHECK(a->profile.elo == 1000 && a->profile.wins == 3 && a->profile.losses == 1);
    CHECK(accountFetchLeaderboard(a) == 0);
    CHECK(a->leaderboardCount == 2);
    CHECK(strcmp(a->leaderboard[0].username, "alice") == 0 && a->leaderboard[0].elo == 1500);
    CHECK(a->leaderboard[1].elo == 1200);
    CHECK(accountReportMatchResult(a, "uid-opp", true) == 0);
    CHECK(a->profile.elo == 1016);
    CHECK(a->profile.wins == 4 && a->profile.losses == 1);
    CHECK(bodiesContain("\"winner\":\"uid-self\""));
    CHECK(bodiesContain("\"a_elo\":1000"));
    CHECK(bodiesContain("\"b_elo\":1000"));
    CHECK(bodiesContain("\"elo\":1016"));
    CHECK(bodiesContain("\"elo\":984"));
    g_callCount = 0;
    CHECK(accountReportMatchResult(a, "uid-opp", false) == 0);
    CHECK(a->profile.elo == 999);
    CHECK(a->profile.losses == 2);
    CHECK(bodiesContain("\"winner\":\"uid-opp\""));
    freeAccountState(a);
    profileSetTransport(NULL);
}
void test_mock_signup_creates_profile_with_uniquified_name(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 0;
    AccountState *a = mockAccount();
    CHECK(accountSignup(a, "new@matrix.io", "hunter2") == 0);
    CHECK(a->session.valid);
    CHECK(strcmp(a->session.userId, "uid-new") == 0);
    CHECK(accountFetchProfile(a) == 0);
    CHECK(a->profileLoaded);
    CHECK(strcmp(a->profile.username, "new1") == 0);
    CHECK(bodiesContain("\"username\":\"new\""));
    CHECK(bodiesContain("\"username\":\"new1\""));
    freeAccountState(a);
    profileSetTransport(NULL);
}
void test_mock_transport_failure_and_bad_auth(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 1;
    AccountState *a = mockAccount();
    CHECK(accountLogin(a, "neo@matrix.io", "hunter2") == 1);
    CHECK(strcmp(a->statusMsg, "network error") == 0);
    CHECK(!a->session.valid);
    AccountState *b = mockAccount();
    b->config.loaded = false;
    CHECK(accountLogin(b, "x@y.z", "hunter2") == 2);
    CHECK(strstr(b->statusMsg, "anon key not baked") != NULL);
    freeAccountState(a);
    freeAccountState(b);
    profileSetTransport(NULL);
}
void test_msg_hello_carries_user_id(void) {
    GameState *gs = createGameState();
    HelloPayload hello;
    memset(&hello, 0, sizeof(hello));
    snprintf(hello.name, sizeof(hello.name), "neo");
    snprintf(hello.userId, sizeof(hello.userId), "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee");
    NetMessage msg = { MSG_HELLO, sizeof(HelloPayload) };
    handleNetMessage(gs, &msg, (char *)&hello, sizeof(HelloPayload));
    CHECK(strcmp(gs->networkState->hostUsername, "neo") == 0);
    CHECK(strcmp(gs->networkState->peerUserId, "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee") == 0);
    char legacy[25];
    memset(legacy, 0, sizeof(legacy));
    snprintf(legacy, sizeof(legacy), "old");
    NetMessage msg2 = { MSG_HELLO, 25 };
    handleNetMessage(gs, &msg2, legacy, 25);
    CHECK(strcmp(gs->networkState->hostUsername, "old") == 0);
    CHECK(gs->networkState->peerUserId[0] == '\0');
    freeGameState(gs);
}
void test_msg_hello_hostile_userid(void) {
    GameState *gs = createGameState();
    HelloPayload hello;
    memset(&hello, 0, sizeof(hello));
    snprintf(hello.name, sizeof(hello.name), "neo");
    NetMessage msg = { MSG_HELLO, sizeof(HelloPayload) };
    snprintf(hello.userId, sizeof(hello.userId), "123e4567-e89b-12d3-a456-426614174000");
    handleNetMessage(gs, &msg, (char *)&hello, sizeof(HelloPayload));
    CHECK(strcmp(gs->networkState->peerUserId, "123e4567-e89b-12d3-a456-426614174000") == 0);
    memset(hello.userId, 'G', 64);
    handleNetMessage(gs, &msg, (char *)&hello, sizeof(HelloPayload));
    CHECK(gs->networkState->peerUserId[0] == '\0');
    memset(hello.userId, 'A', 64);
    handleNetMessage(gs, &msg, (char *)&hello, sizeof(HelloPayload));
    CHECK(strlen(gs->networkState->peerUserId) == 63);
    CHECK(gs->networkState->peerUserId[63] == '\0');
    char shortPayload[33];
    memset(shortPayload, 'Z', sizeof(shortPayload));
    NetMessage msg2 = { MSG_HELLO, 33 };
    handleNetMessage(gs, &msg2, shortPayload, 33);
    CHECK(gs->networkState->peerUserId[0] == '\0');
    freeGameState(gs);
}
void test_report_match_escapes_ids(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 0;
    AccountState *a = mockAccount();
    snprintf(a->session.userId, sizeof(a->session.userId), "x\" OR 1=1 --");
    snprintf(a->session.accessToken, sizeof(a->session.accessToken), "AT");
    a->session.valid = true;
    snprintf(a->profile.id, sizeof(a->profile.id), "x\" OR 1=1 --");
    a->profile.elo = 1000;
    a->profileLoaded = true;
    CHECK(accountReportMatchResult(a, "bobby\"; DROP TABLE profiles;--", true) == 0);
    bool foundEncSelf = false, foundEncOpp = false, foundBody = false, foundWinner = false;
    for (int i = 0; i < g_callCount && i < 24; i++) {
        if (strstr(g_urls[i], "id=eq.x%22%20OR%201%3D1%20--")) foundEncSelf = true;
        if (strstr(g_urls[i], "id=eq.bobby%22%3B%20DROP")) foundEncOpp = true;
        if (strstr(g_bodies[i], "\"b\":\"bobby\\\"; DROP TABLE profiles;--\"")) foundBody = true;
        if (strstr(g_bodies[i], "\"winner\":\"x\\\" OR 1=1 --\"")) foundWinner = true;
    }
    CHECK(foundEncSelf);
    CHECK(foundEncOpp);
    CHECK(foundBody);
    CHECK(foundWinner);
    freeAccountState(a);
    profileSetTransport(NULL);
}
void test_session_file_private_and_atomic(void) {
    Session s;
    memset(&s, 0, sizeof(s));
    snprintf(s.accessToken, sizeof(s.accessToken), "AT");
    snprintf(s.refreshToken, sizeof(s.refreshToken), "RT");
    snprintf(s.userId, sizeof(s.userId), "uid-1");
    snprintf(s.email, sizeof(s.email), "a@b.c");
    s.valid = true;
    remove("/tmp/test_session_sec.txt");
    CHECK(saveSessionFile(&s, "/tmp/test_session_sec.txt"));
    struct stat st;
    CHECK(stat("/tmp/test_session_sec.txt", &st) == 0);
    CHECK((st.st_mode & 0777) == 0600);
    CHECK(access("/tmp/test_session_sec.txt.tmp", F_OK) != 0);
    Session s2;
    CHECK(loadSessionFile(&s2, "/tmp/test_session_sec.txt"));
    CHECK(strcmp(s2.accessToken, "AT") == 0);
    CHECK(strcmp(s2.userId, "uid-1") == 0);
}
void test_ko_report_host_authoritative(void) {
    profileSetTransport(mockTransport);
    GameState *gs = createGameState();
    AccountState *a = gs->account;
    snprintf(a->config.supabaseUrl, sizeof(a->config.supabaseUrl), "https://example.supabase.co");
    snprintf(a->config.anonKey, sizeof(a->config.anonKey), "anon-key");
    a->config.loaded = true;
    snprintf(a->session.userId, sizeof(a->session.userId), "uid-self");
    snprintf(a->session.accessToken, sizeof(a->session.accessToken), "AT");
    a->session.valid = true;
    snprintf(a->profile.id, sizeof(a->profile.id), "uid-self");
    a->profile.elo = 1000;
    a->profileLoaded = true;
    gs->menuState->whichMenu = multiplayerMenu;
    snprintf(gs->networkState->peerUserId, sizeof(gs->networkState->peerUserId), "uid-opp");
    gs->networkState->player = server;
    gs->networkState->matchReported = false;
    seriesBegin(&gs->networkState->series, 1);
    seriesStartRound(&gs->networkState->series, 1);
    g_callCount = 0;
    KoPayload ko = { 1 };
    NetMessage msg = { MSG_KO, sizeof(ko) };
    handleNetMessage(gs, &msg, (char *)&ko, sizeof(ko));
    CHECK(gs->networkState->matchReported);
    CHECK(gs->networkState->series.phase == MATCH_SERIES_OVER);
    int afterFirst = g_callCount;
    CHECK(afterFirst > 0);
    handleNetMessage(gs, &msg, (char *)&ko, sizeof(ko));
    CHECK(g_callCount == afterFirst);
    // a joiner never decides rounds or reports
    gs->networkState->player = client;
    gs->networkState->matchReported = false;
    seriesBegin(&gs->networkState->series, 1);
    seriesStartRound(&gs->networkState->series, 1);
    g_callCount = 0;
    handleNetMessage(gs, &msg, (char *)&ko, sizeof(ko));
    CHECK(!gs->networkState->matchReported);
    CHECK(gs->networkState->series.phase == MATCH_PLAYING);
    CHECK(g_callCount == 0);
    // the joiner walking out of a single game: the host reports a win, keeps its lobby
    gs->networkState->player = server;
    gs->networkState->matchReported = false;
    gs->menuState->whichMenu = multiplayerMenu;
    gs->networkState->peerConnected = true;
    gs->networkState->peer = (void *)1;
    g_callCount = 0;
    handlePeerLeft(gs);
    CHECK(gs->networkState->matchReported);
    CHECK(g_callCount > 0);
    CHECK(gs->menuState->whichMenu == lobbyMenu);
    gs->networkState->player = client;
    gs->networkState->matchReported = false;
    gs->menuState->whichMenu = multiplayerMenu;
    seriesBegin(&gs->networkState->series, 1);
    seriesStartRound(&gs->networkState->series, 1);
    gs->networkState->peerConnected = true;
    gs->networkState->peer = NULL;
    g_callCount = 0;
    handlePeerLeft(gs);
    CHECK(g_callCount == 0);
    CHECK(gs->menuState->whichMenu == onlineMenu);
    freeGameState(gs);
    profileSetTransport(NULL);
}
void test_email_password_auth_flow(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 0;
    AccountState *a = mockAccount();
    CHECK(accountLogin(a, "neo@matrix.io", "hunter2") == 0);
    CHECK(strstr(g_urls[0], "/auth/v1/token?grant_type=password") != NULL);
    CHECK(strcmp(g_bodies[0], "{\"email\":\"neo@matrix.io\",\"password\":\"hunter2\"}") == 0);
    CHECK(a->session.valid);
    CHECK(strcmp(a->session.userId, "uid-self") == 0);
    CHECK(strcmp(a->session.accessToken, "AT") == 0);
    CHECK(strcmp(a->session.email, "neo@matrix.io") == 0);
    g_callCount = 0;
    AccountState *b = mockAccount();
    CHECK(accountLogin(b, "neo@matrix.io", "wrong") == 3);
    CHECK(strstr(g_urls[0], "/auth/v1/token?grant_type=password") != NULL);
    CHECK(strcmp(g_bodies[0], "{\"email\":\"neo@matrix.io\",\"password\":\"wrong\"}") == 0);
    CHECK(strstr(b->statusMsg, "Invalid login credentials") != NULL);
    CHECK(!b->session.valid);
    g_callCount = 0;
    CHECK(accountLogin(b, "neo@matrix.io", "a") == 0);
    CHECK(strcmp(g_bodies[0], "{\"email\":\"neo@matrix.io\",\"password\":\"a\"}") == 0);
    CHECK(b->session.valid);
    g_callCount = 0;
    CHECK(accountSignup(b, "new@matrix.io", "p w!\"x") == 0);
    CHECK(strstr(g_urls[0], "/auth/v1/signup") != NULL);
    CHECK(strcmp(g_bodies[0], "{\"email\":\"new@matrix.io\",\"password\":\"p w!\\\"x\"}") == 0);
    CHECK(b->session.valid);
    CHECK(strcmp(b->session.userId, "uid-new") == 0);
    freeAccountState(a);
    freeAccountState(b);
    profileSetTransport(NULL);
}
void test_disconnect_mid_series_awards_by_games_won(void) {
    profileSetTransport(mockTransport);
    GameState *gs = createGameState();
    AccountState *a = gs->account;
    snprintf(a->config.supabaseUrl, sizeof(a->config.supabaseUrl), "https://example.supabase.co");
    snprintf(a->config.anonKey, sizeof(a->config.anonKey), "anon-key");
    a->config.loaded = true;
    snprintf(a->session.userId, sizeof(a->session.userId), "uid-self");
    snprintf(a->session.accessToken, sizeof(a->session.accessToken), "AT");
    a->session.valid = true;
    snprintf(a->profile.id, sizeof(a->profile.id), "uid-self");
    a->profile.elo = 1000;
    a->profileLoaded = true;
    gs->menuState->whichMenu = multiplayerMenu;
    snprintf(gs->networkState->peerUserId, sizeof(gs->networkState->peerUserId), "uid-opp");
    gs->networkState->player = server;
    gs->networkState->matchReported = false;
    gs->networkState->peerConnected = true;
    gs->networkState->peer = (void *)1;
    seriesBegin(&gs->networkState->series, 5);
    seriesStartRound(&gs->networkState->series, 4);
    gs->networkState->series.wins[SERIES_SIDE_HOST] = 2;
    gs->networkState->series.wins[SERIES_SIDE_CLIENT] = 1;
    CHECK(seriesLeader(&gs->networkState->series) == SERIES_SIDE_HOST);
    g_callCount = 0;
    handlePeerLeft(gs);
    CHECK(gs->networkState->matchReported);
    CHECK(g_callCount > 0);
    CHECK(gs->networkState->series.phase == MATCH_IDLE);
    CHECK(gs->menuState->whichMenu == lobbyMenu);
    freeGameState(gs);
    profileSetTransport(NULL);
}
void test_guest_login_creates_local_session_no_http(void) {
    profileSetTransport(mockTransport);
    AccountState *a = mockAccount();
    g_callCount = 0;
    CHECK(accountLoginGuest(a) == 0);
    CHECK(g_callCount == 0);
    CHECK(a->session.valid);
    CHECK(a->session.guest);
    CHECK(isGuestId(a->session.userId));
    CHECK(strncmp(a->session.userId, "guest-", 6) == 0);
    CHECK(strncmp(a->profile.username, "Guest-", 6) == 0);
    CHECK(a->profileLoaded);
    Session s2;
    char json[2048];
    sessionToJson(&a->session, json, sizeof(json));
    CHECK(sessionFromJson(json, &s2));
    CHECK(s2.guest);
    CHECK(strcmp(s2.userId, a->session.userId) == 0);
    CHECK(strcmp(s2.guestName, a->session.guestName) == 0);
    Session s3;
    CHECK(saveSessionFile(&a->session, "/tmp/test_guest_session.txt"));
    CHECK(loadSessionFile(&s3, "/tmp/test_guest_session.txt"));
    CHECK(s3.guest);
    CHECK(strcmp(s3.userId, a->session.userId) == 0);
    CHECK(strcmp(s3.guestName, a->session.guestName) == 0);
    freeAccountState(a);
    profileSetTransport(NULL);
}
void test_guest_flag_json_parsing(void) {
    Session s;
    CHECK(sessionFromJson("{\"access_token\":\"x\",\"refresh_token\":\"y\",\"user_id\":\"guest-abc\",\"guest\":true,\"guest_name\":\"Guest-1234\"}", &s));
    CHECK(s.guest);
    CHECK(strcmp(s.guestName, "Guest-1234") == 0);
    CHECK(sessionFromJson("{\"access_token\":\"x\",\"refresh_token\":\"y\",\"user_id\":\"uid-real\"}", &s));
    CHECK(!s.guest);
    CHECK(s.guestName[0] == '\0');
    CHECK(isGuestId("guest-abc"));
    CHECK(!isGuestId("uid-real"));
    CHECK(!isGuestId(NULL));
}
void test_elo_skipped_when_guest_involved(void) {
    profileSetTransport(mockTransport);
    AccountState *a = mockAccount();
    snprintf(a->session.userId, sizeof(a->session.userId), "uid-self");
    snprintf(a->session.accessToken, sizeof(a->session.accessToken), "AT");
    a->session.valid = true;
    a->profileLoaded = true;
    a->profile.elo = 1000;
    g_callCount = 0;
    CHECK(accountReportMatchResult(a, "guest-deadbeef", true) == 0);
    CHECK(g_callCount == 0);
    CHECK(accountLoginGuest(a) == 0);
    g_callCount = 0;
    CHECK(accountReportMatchResult(a, "uid-opp", true) == 0);
    CHECK(g_callCount == 0);
    freeAccountState(a);
    profileSetTransport(NULL);
}
void test_guest_username_update_is_local_only(void) {
    profileSetTransport(mockTransport);
    AccountState *a = mockAccount();
    CHECK(accountLoginGuest(a) == 0);
    g_callCount = 0;
    CHECK(accountUpdateUsername(a, "guesty") == 0);
    CHECK(g_callCount == 0);
    CHECK(strcmp(a->profile.username, "guesty") == 0);
    CHECK(strcmp(a->session.guestName, "guesty") == 0);
    Session s;
    char json[2048];
    sessionToJson(&a->session, json, sizeof(json));
    CHECK(sessionFromJson(json, &s));
    CHECK(strcmp(s.guestName, "guesty") == 0);
    CHECK(s.guest);
    freeAccountState(a);
    profileSetTransport(NULL);
}
void test_password_login_is_not_guest(void) {
    profileSetTransport(mockTransport);
    AccountState *a = mockAccount();
    CHECK(accountLogin(a, "neo@matrix.io", "hunter2") == 0);
    CHECK(a->session.valid);
    CHECK(!a->session.guest);
    CHECK(!isGuestId(a->session.userId));
    freeAccountState(a);
    profileSetTransport(NULL);
}

void test_disconnect_series_tie_is_draw_no_report(void) {
    profileSetTransport(mockTransport);
    GameState *gs = createGameState();
    AccountState *a = gs->account;
    snprintf(a->config.supabaseUrl, sizeof(a->config.supabaseUrl), "https://example.supabase.co");
    snprintf(a->config.anonKey, sizeof(a->config.anonKey), "anon-key");
    a->config.loaded = true;
    snprintf(a->session.userId, sizeof(a->session.userId), "uid-self");
    snprintf(a->session.accessToken, sizeof(a->session.accessToken), "AT");
    a->session.valid = true;
    snprintf(a->profile.id, sizeof(a->profile.id), "uid-self");
    a->profile.elo = 1000;
    a->profileLoaded = true;
    gs->menuState->whichMenu = multiplayerMenu;
    snprintf(gs->networkState->peerUserId, sizeof(gs->networkState->peerUserId), "uid-opp");
    gs->networkState->player = server;
    gs->networkState->matchReported = false;
    gs->networkState->peerConnected = true;
    gs->networkState->peer = (void *)1;
    seriesBegin(&gs->networkState->series, 5);
    seriesStartRound(&gs->networkState->series, 4);
    gs->networkState->series.wins[SERIES_SIDE_HOST] = 1;
    gs->networkState->series.wins[SERIES_SIDE_CLIENT] = 1;
    CHECK(seriesLeader(&gs->networkState->series) == -1);
    g_callCount = 0;
    handlePeerLeft(gs);
    CHECK(gs->networkState->matchReported);
    CHECK(g_callCount == 0);
    CHECK(gs->networkState->series.phase == MATCH_IDLE);
    freeGameState(gs);
    profileSetTransport(NULL);
}

static GameState *signupGame(const char *email, const char *password) {
    remove(SESSION_FILE);
    GameState *gs = createGameState();
    // a guest session left over from earlier must not hide the confirmation notice
    gs->account->session.valid = true;
    gs->account->session.guest = true;
    AccountState *a = gs->account;
    snprintf(a->config.supabaseUrl, sizeof(a->config.supabaseUrl), "https://example.supabase.co");
    snprintf(a->config.anonKey, sizeof(a->config.anonKey), "anon-key");
    a->config.loaded = true;
    LoginMenu *m = gs->menuState->loginMenu;
    snprintf(m->email, sizeof(m->email), "%s", email);
    snprintf(m->password, sizeof(m->password), "%s", password);
    m->passwordLen = (int)strlen(password);
    gs->menuState->whichMenu = loginMenu;
    return gs;
}
void test_signup_short_password_never_hits_the_network(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 0;
    GameState *gs = signupGame("new@matrix.io", "abc");
    loginSignup(gs->menuState);
    CHECK(g_callCount == 0);
    CHECK(strcmp(gs->account->statusMsg, SIGNUP_SHORT_PASSWORD_MSG) == 0);
    CHECK(!gs->account->statusInfo);
    CHECK(strstr(gs->account->statusMsg, "HTTP") == NULL);
    CHECK(gs->menuState->whichMenu == loginMenu);
    CHECK(accountSignup(gs->account, "new@matrix.io", "12345") == 4);
    CHECK(g_callCount == 0);
    freeGameState(gs);
    // the server's own weak_password answer reads the same way
    g_callCount = 0;
    AccountState *a = mockAccount();
    CHECK(accountSignup(a, "weak@matrix.io", "longenough") == 3);
    CHECK(g_callCount == 1);
    CHECK(strcmp(a->statusMsg, SIGNUP_SHORT_PASSWORD_MSG) == 0);
    freeAccountState(a);
    profileSetTransport(NULL);
}
void test_signup_with_autoconfirm_logs_straight_in(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 0;
    GameState *gs = signupGame("new@matrix.io", "hunter22");
    loginSignup(gs->menuState);
    CHECK(gs->account->session.valid);
    CHECK(gs->account->profileLoaded);
    CHECK(gs->menuState->whichMenu == onlineMenu);
    CHECK(gs->menuState->leaderboardStale);
    freeGameState(gs);
    remove(SESSION_FILE);
    profileSetTransport(NULL);
}
void test_signup_needing_confirmation_says_check_your_email(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 0;
    GameState *gs = signupGame("confirm@matrix.io", "hunter22");
    loginSignup(gs->menuState);
    CHECK(g_callCount == 1);
    CHECK(accountSignup(gs->account, "confirm@matrix.io", "hunter22") == SIGNUP_PENDING);
    CHECK(gs->menuState->whichMenu == loginMenu);
    CHECK(strcmp(gs->account->statusMsg, "check your email to confirm, then log in") == 0);
    CHECK(gs->account->statusInfo);
    // a later failure is an error again, not the gold notice
    g_callCount = 0;
    CHECK(accountLogin(gs->account, "neo@matrix.io", "wrong") == 3);
    CHECK(!gs->account->statusInfo);
    freeGameState(gs);
    remove(SESSION_FILE);
    profileSetTransport(NULL);
}
void test_guest_leaderboard_sends_no_bearer(void) {
    profileSetTransport(mockTransport);
    g_callCount = 0;
    g_failNext = 0;
    AccountState *a = mockAccount();
    CHECK(accountLoginGuest(a) == 0);
    g_callCount = 0;
    CHECK(accountFetchLeaderboard(a) == 0);
    CHECK(g_callCount == 1);
    CHECK(strstr(g_headers[0], "apikey: anon-key") != NULL);
    CHECK(strstr(g_headers[0], "Authorization") == NULL);
    CHECK(a->leaderboardCount == 2);
    // a real session still sends its token
    CHECK(accountLogin(a, "neo@matrix.io", "hunter2") == 0);
    g_callCount = 0;
    CHECK(accountFetchLeaderboard(a) == 0);
    CHECK(strstr(g_headers[0], "Authorization: Bearer AT") != NULL);
    freeAccountState(a);
    remove(SESSION_FILE);
    profileSetTransport(NULL);
}
