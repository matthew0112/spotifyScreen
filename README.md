# Spotify Screen
I wanted to make a basic spotify controller for my desk. It has made it easier to see what song is playing and allow me to skip it if I don't like it. Meaning less picking up my phone and less distractions

## Features
- Song Name
- Song Artists
- Seeking
- Song Duration
- Play and Pausing
- Skiping
- Previousing???
- Shuffling
- Repeating

## Setup
### Wiring
1. Follow the [Arduino Guide to installing the Display Sheild](https://docs.arduino.cc/tutorials/giga-display-shield/getting-started/#hardware-setup:~:text=Hardware%20Setup,damaged)
2. Done!
### Software
1. Go to [Spotify Dashboard](https://developer.spotify.com/dashboard)
2. Click "Create an app" and follow the prompts
    - The Name and Description can be what ever you want
    - Add the Redirect URI of https://spotify-refresh-token-generator.netlify.app
    - Enable the "Web API"
3. Go to the [Refresh Token Generator](https://spotify-refresh-token-generator.netlify.app/#welcome) and follow the prompts
    - Add the Scopes:
        - user-read-playback-state
        - user-modify-playback-state
4. Take the Refresh Token and Put it in [Arduino Secrets](arduino_secrets.h)
5. Also enter your WiFi SSID and Password
6. Before you complile you may need to ajust your Arduino H7 Video Settings:
    1. Go to: C:\Users\<USERNAME>\AppData\Local\Arduino15\packages\arduino\hardware\mbed_giga\<VERSION>\libraries\Arduino_H7_Video\src
    2. Find lv_conf_8.h and lv_conf_9.h
    3. In both of those files go roughly to line 355
    4. find the lin :
    
        `#define LV_FONT_MONTSERRAT_28 0`
    
         and change it to:
     
        `#define LV_FONT_MONTSERRAT_28 1`
7. Compile [Spotify Screen](spotifyScreen.ino) and if everything goes well it should work! 