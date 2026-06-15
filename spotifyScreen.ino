#include <ArduinoJson.h>
#include <ArduinoHttpClient.h>
#include <WiFi.h>
#include <WifiSSLClient.h>
#include "Arduino_H7_Video.h"
#include "Arduino_GigaDisplayTouch.h"
#include "lvgl.h"
#include "arduino_secrets.h"

Arduino_H7_Video Display(800, 480, GigaDisplayShield);
Arduino_GigaDisplayTouch TouchDetector;

int status = WL_IDLE_STATUS;

const String serverAddress = "api.spotify.com";
String accessToken = "";
WiFiSSLClient wifiClient;
HttpClient client = HttpClient(wifiClient, serverAddress, 443);

const unsigned long tokenRefreshInterval = 3000000; 
unsigned long lastTokenRefresh = 0;

unsigned long lastUpdate = 0;

lv_obj_t *titleLabel;
lv_obj_t *artistLabel;
lv_obj_t *playBtn;
lv_obj_t *playLabel;
lv_obj_t *seekSlider;
lv_obj_t *shuffleBtn;
lv_obj_t *repeatBtn;
lv_obj_t *timeElsapedLabel;
lv_obj_t *timeLeftLabel;

bool playing = false;
bool userSeeking = false;
bool shuffleEnabled = false;
String repeatState = "off";
int currentProgressMs = 0;
int currentDurationMs = 0;
unsigned long lastSpotifyUpdate = 0;

void setup() {
    Display.begin();
    TouchDetector.begin();

   //WiFi
    if (WiFi.status() == WL_NO_MODULE) {
        while (true);
    }

    while (status != WL_CONNECTED) {
        WiFi.setHostname("spotify");
        status = WiFi.begin(SSID, PASS);
        delay(3000);
    }

    updateToken();
    lastTokenRefresh = millis(); // Initialize the timer anchor

    createMediaScreen();
}

void loop() {
    lv_timer_handler();

    if (millis() - lastUpdate > 1000) {
        getCurrentSong();
        lastUpdate = millis();
    } else if (playing) {
        int estimatedProgress = currentProgressMs + (millis() - lastSpotifyUpdate);
        estimatedProgress = min(estimatedProgress, currentDurationMs);
        lv_label_set_text(timeElsapedLabel, formatTime(estimatedProgress).c_str());
        lv_label_set_text(timeLeftLabel, ("-" + formatTime(currentDurationMs - estimatedProgress)).c_str());
        if (!userSeeking) {
            if (currentDurationMs > 0) {
                int percent = (estimatedProgress * 100) / currentDurationMs;
                lv_slider_set_value(seekSlider, percent, LV_ANIM_OFF);
            } 
        }
    }

    if (millis() - lastTokenRefresh >= tokenRefreshInterval) {
        updateToken();
        lastTokenRefresh = millis(); // Reset the timer anchor
    }

    delay(5);
}

String formatTime(int ms) {
    int totalSeconds = ms / 1000;

    int minutes = totalSeconds / 60;
    int seconds = totalSeconds % 60;

    char buffer[16];

    sprintf(buffer, "%d:%02d", minutes, seconds);

    return String(buffer);
}

//Events
static void play_event(lv_event_t *e) {
  playing = !playing;

  lv_label_set_text(playLabel, playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);

  if (playing) {
    spotifyPlay();
  } else {
    spotifyPause();
  }
}
static void next_event(lv_event_t *e) {
  spotifyNext();
}
static void prev_event(lv_event_t *e) {
  spotifyPrevious();
}
static void seek_event(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {
        int percent = lv_slider_get_value(seekSlider);
        spotifySeek(percent);
    }
}
static void shuffle_event(lv_event_t *e) {
    shuffleEnabled = !shuffleEnabled;
    spotifyShuffle(shuffleEnabled);
}

static void repeat_event(lv_event_t *e){
    if(repeatState == "off") repeatState = "context";
    else if(repeatState == "context") repeatState = "track";
    else repeatState = "off";

    spotifyRepeat(repeatState);
}

void createMediaScreen() {
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(0x000000), 0);
    lv_obj_set_scroll_dir(lv_scr_act(), LV_DIR_VER);

    // Song Title
    titleLabel = lv_label_create(lv_scr_act());

    lv_label_set_text(titleLabel, "Song Title");
    lv_label_set_long_mode(titleLabel, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(titleLabel, &lv_font_montserrat_28, 0);

    lv_obj_align(titleLabel, LV_ALIGN_CENTER, 0, -65);
    lv_obj_set_style_text_color(titleLabel, lv_color_white(), 0);
    lv_obj_set_style_text_align(titleLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    // Artist
    artistLabel = lv_label_create(lv_scr_act());

    lv_label_set_text(artistLabel, "Artist");

    lv_obj_align(artistLabel, LV_ALIGN_CENTER, 0, -40);
    lv_obj_set_style_text_color(artistLabel, lv_color_hex(0xB3B3B3), 0);

    // Progress Bar
    seekSlider = lv_slider_create(lv_scr_act());
    lv_obj_set_size(seekSlider, 440, 15);
    lv_slider_set_range(seekSlider, 0, 100);

    lv_obj_align(seekSlider, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(seekSlider, lv_color_hex(0x1DB954), LV_PART_INDICATOR);
    lv_obj_add_event_cb(seekSlider, seek_event, LV_EVENT_ALL, NULL);

    //Time Labels
    timeElsapedLabel = lv_label_create(lv_scr_act());
    lv_label_set_text(timeElsapedLabel, "0:00");
    lv_obj_align_to(timeElsapedLabel, seekSlider, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_obj_set_style_text_color(timeElsapedLabel, lv_color_hex(0xB3B3B3), 0);

    timeLeftLabel = lv_label_create(lv_scr_act());
    lv_label_set_text(timeLeftLabel, "-0:00");
    lv_obj_align_to(timeLeftLabel, seekSlider, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 10);
    lv_obj_set_style_text_color(timeLeftLabel, lv_color_hex(0xB3B3B3), 0);

    // Shuffle Button
    shuffleBtn = lv_btn_create(lv_scr_act());
    lv_obj_set_size(shuffleBtn, 40, 40);
    lv_obj_set_style_radius(shuffleBtn, 2.5, LV_PART_MAIN);

    lv_obj_add_event_cb(shuffleBtn, shuffle_event, LV_EVENT_CLICKED, NULL);

    lv_obj_t *shuffleLabel = lv_label_create(shuffleBtn);
    lv_label_set_text(shuffleLabel, LV_SYMBOL_SHUFFLE);
    lv_obj_center(shuffleLabel);
    

    //Previous Button
    lv_obj_t *prevBtn = lv_btn_create(lv_scr_act());
    lv_obj_set_size(prevBtn, 60, 60);
    lv_obj_set_style_radius(prevBtn, 3.75, LV_PART_MAIN);

    lv_obj_t *prevLabel = lv_label_create(prevBtn);
    lv_label_set_text(prevLabel, LV_SYMBOL_PREV);
    lv_obj_center(prevLabel);

    lv_obj_add_event_cb(prevBtn, prev_event, LV_EVENT_CLICKED,NULL);

    // Play Button
    playBtn = lv_btn_create(lv_scr_act());
    lv_obj_set_size(playBtn, 80, 80);
    lv_obj_set_style_radius(playBtn, 5, LV_PART_MAIN);

    lv_obj_add_event_cb(playBtn, play_event, LV_EVENT_CLICKED, NULL);

    playLabel = lv_label_create(playBtn);
    lv_label_set_text(playLabel, LV_SYMBOL_PLAY);
    lv_obj_center(playLabel);

    //Skip Button
    lv_obj_t *nextBtn = lv_btn_create(lv_scr_act());
    lv_obj_set_size(nextBtn, 60, 60);
    lv_obj_set_style_radius(nextBtn, 3.75, LV_PART_MAIN);
    lv_obj_t *nextLabel = lv_label_create(nextBtn);
    lv_label_set_text(nextLabel, LV_SYMBOL_NEXT);
    lv_obj_center(nextLabel);

    lv_obj_add_event_cb(nextBtn, next_event, LV_EVENT_CLICKED, NULL);

    //Repeat Button
    repeatBtn = lv_btn_create(lv_scr_act());
    lv_obj_set_size(repeatBtn, 40, 40);
    lv_obj_set_style_radius(repeatBtn, 2.5, LV_PART_MAIN);
    lv_obj_t *repeatLabel = lv_label_create(repeatBtn);
    lv_label_set_text(repeatLabel, LV_SYMBOL_LOOP);
    lv_obj_center(repeatLabel);

    lv_obj_add_event_cb(repeatBtn, repeat_event, LV_EVENT_CLICKED, NULL);

    lv_obj_align_to(playBtn, seekSlider, LV_ALIGN_OUT_BOTTOM_MID, 0, 40);
    lv_obj_align_to(prevBtn, playBtn, LV_ALIGN_OUT_LEFT_MID, -30, 0);
    lv_obj_align_to(nextBtn, playBtn, LV_ALIGN_OUT_RIGHT_MID, 30, 0);
    lv_obj_align_to(shuffleBtn, prevBtn, LV_ALIGN_OUT_LEFT_MID, -30, 0);
    lv_obj_align_to(repeatBtn, nextBtn, LV_ALIGN_OUT_RIGHT_MID, 30, 0);
}

void updateTrack(String title, String artist, bool shuffleEnabled, String repeatState) {
    lv_label_set_text(titleLabel, title.c_str());
    lv_label_set_text(artistLabel, artist.c_str());
    if (shuffleEnabled) {
        lv_obj_set_style_bg_color(shuffleBtn, lv_color_hex(0x1DB954), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_obj_set_style_bg_color(shuffleBtn, lv_color_make(50, 50, 50), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (repeatState == "context") {
        lv_obj_set_style_bg_color(repeatBtn, lv_color_hex(0x1DB954), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else if (repeatState == "track") {
        lv_obj_set_style_bg_color(repeatBtn, lv_color_hex(0xb91d1d), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_obj_set_style_bg_color(repeatBtn, lv_color_make(50, 50, 50), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_obj_set_style_bg_opa(shuffleBtn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(repeatBtn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
}

//Spotify Controls
bool updateToken() {
    // Use the main global client to route to the auth server route
    if (!client.connect("accounts.spotify.com", 443)) {
        return false;
    }

    // 1. Prepare payload body
    String body = "grant_type=refresh_token&refresh_token=" + String(REFRESH_TOKEN);

    // 2. Send the HTTP POST Request
    client.println("POST /api/token HTTP/1.1");
    client.println("Host: accounts.spotify.com");
    client.println("Content-Type: application/x-www-form-urlencoded");
    client.println("Authorization: Basic MWNjYjIzOGFkNjdjNDJkOWExNjVhYzU2YjdkN2RhYjM6OWM0YTk1MTQwYjI1NDE1Nzg0NjFiNjczMTExMjEyMDc=");
    client.print("Content-Length: "); client.println(body.length());
    client.println("Connection: close");
    client.println(); // Empty line separating headers from body
    client.print(body); // Send the payload body

    // 3. Skip HTTP response headers
    while (client.connected()) {
        String line = client.readStringUntil('\n');
        if (line == "\r") {
            break; // Headers ended
        }
    }

    // 4. Read the JSON body payload
    String response = client.readString();
    
    // Stop the socket cleanly so getCurrentSong() can pick it back up
    wifiClient.stop(); 

    // 5. Parse the JSON Response
    JsonDocument doc; 
    DeserializationError error = deserializeJson(doc, response);

    if (error) {
        return false;
    }

    // 6. Extract and save the token globally
    if (doc.containsKey("access_token")) {
        const char* rawToken = doc["access_token"];
        
        // Update your global string with "Bearer " prefixed
        accessToken = "Bearer " + String(rawToken); 
        
        return true;
    } else {
        return false;
    }
}

DynamicJsonDocument spotifyDoc(16384);

void getCurrentSong() {
    spotifyDoc.clear();

    client.beginRequest();
    client.get("/v1/me/player");

    client.sendHeader("Authorization", accessToken);
    client.sendHeader("Content-Length", 0);

    client.endRequest();

    int statusCode = client.responseStatusCode();
    String response = client.responseBody();

    wifiClient.stop();

    if (statusCode == 200) {
        
        DeserializationError error = deserializeJson(spotifyDoc, response);

        if (!error) {
            if (spotifyDoc["item"].isNull() || spotifyDoc["item"]["artists"][0]["name"].isNull()) {
                return;
            }
            const char* songName = spotifyDoc["item"]["name"];
            String artistName = "";

            JsonArray artists = spotifyDoc["item"]["artists"].as<JsonArray>();

            for (JsonObject artist : artists) {
                if (artistName.length() > 0) artistName += ", ";
                artistName += artist["name"].as<const char*>();
            }
            bool isPlaying = spotifyDoc["is_playing"];
            lv_label_set_text(playLabel, isPlaying ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
            playing = isPlaying;
            int progressMs = spotifyDoc["progress_ms"];
            int durationMs = spotifyDoc["item"]["duration_ms"];

            if (durationMs <= 0) {
                return;
            }
            currentDurationMs = durationMs;

            shuffleEnabled = spotifyDoc["shuffle_state"];

            repeatState = spotifyDoc["repeat_state"].as<String>();

            currentProgressMs = progressMs;
            currentDurationMs = durationMs;
            lastSpotifyUpdate = millis();

            updateTrack(songName, artistName, shuffleEnabled, repeatState);
        }
        
    } else if (statusCode == 401) {
        if (updateToken()) {
            return;
        }

        return;
    }
    
}
void spotifyPause() {
    client.beginRequest();
    client.put("/v1/me/player/pause");

    client.sendHeader("Authorization", accessToken);
    client.sendHeader("Content-Length", 0);

    client.endRequest();

    int statusCode = client.responseStatusCode();
    if (statusCode == 401) {
        if (updateToken()) {
            return;
        }

        return;
    }
}

void spotifyPlay() {
    client.beginRequest();
    client.put("/v1/me/player/play");

    client.sendHeader("Authorization", accessToken);
    client.sendHeader("Content-Length", 0);

    client.endRequest();

    int statusCode = client.responseStatusCode();
    if (statusCode == 401) {
        if (updateToken()) {
            return;
        }

        return;
    }
}

void spotifyNext() {
    client.beginRequest();
    client.post("/v1/me/player/next");

    client.sendHeader("Authorization", accessToken);
    client.sendHeader("Content-Length", 0);

    client.endRequest();

    int statusCode = client.responseStatusCode();
    if (statusCode == 401) {

        if (updateToken()) {
            return;
        }

        return;
    }
}

void spotifyPrevious() {
    client.beginRequest();
    client.post("/v1/me/player/previous");

    client.sendHeader("Authorization", accessToken);
    client.sendHeader("Content-Length", 0);

    client.endRequest();

    int statusCode = client.responseStatusCode();
    if (statusCode == 401) {

        if (updateToken()) {
            
            return;
        }

        return;
    }
}

void spotifySeek(int percent) {
    int position = (currentDurationMs * percent) / 100;

    String path = "/v1/me/player/seek?position_ms=" + String(position);

    client.beginRequest();
    client.put(path);

    client.sendHeader("Authorization", accessToken);

    client.sendHeader("Content-Length", 0);

    client.endRequest();
}

void spotifyShuffle(bool state) {
    String path = "/v1/me/player/shuffle?state=" + String(state ? "true" : "false");

    client.beginRequest();
    client.put(path);
    client.sendHeader("Authorization", accessToken);
    client.sendHeader("Content-Length", 0);

    client.endRequest();
}

void spotifyRepeat(String state) {
    String path = "/v1/me/player/repeat?state=" + state;

    client.beginRequest();
    client.put(path);

    client.sendHeader("Authorization", accessToken);
    client.sendHeader("Content-Length", 0);
    client.endRequest();
}
