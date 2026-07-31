#include <Arduino.h>
#include <FastLED.h>
#include <WebServer.h>
#include <WiFi.h>

namespace {
constexpr char WIFI_SSID[] = "ESP32-Scoreboard";
constexpr char WIFI_PASSWORD[] = "scoreboard";

constexpr uint8_t DATA_PIN = 4;
constexpr uint8_t PIXELS_PER_SEGMENT = 3;
constexpr uint8_t SEGMENTS_PER_DIGIT = 7;
constexpr uint8_t PIXELS_PER_DIGIT = PIXELS_PER_SEGMENT * SEGMENTS_PER_DIGIT;
constexpr uint8_t DIGIT_COUNT = 4;
constexpr uint16_t NUM_LEDS = PIXELS_PER_DIGIT * DIGIT_COUNT;
constexpr uint8_t BRIGHTNESS = 100;
constexpr int SCORE_MIN = 0;
constexpr int SCORE_MAX = 99;

// Daisy-chain order: Team A tens, Team A ones, Team B tens, Team B ones.
constexpr uint8_t TEAM_A_TENS = 0;
constexpr uint8_t TEAM_A_ONES = 1;
constexpr uint8_t TEAM_B_TENS = 2;
constexpr uint8_t TEAM_B_ONES = 3;

CRGB leds[NUM_LEDS];
WebServer server(80);
int teamAScore = 0;
int teamBScore = 0;

// Segment order copied from TestLED.ino. Each row represents digits 0 through 9.
constexpr bool DIGIT_SEGMENTS[10][SEGMENTS_PER_DIGIT] = {
    {1,1,1,0,1,1,1}, {1,0,0,0,1,0,0}, {1,1,0,1,0,1,1},
    {1,1,0,1,1,1,0}, {1,0,1,1,1,0,0}, {0,1,1,1,1,1,0},
    {0,1,1,1,1,1,1}, {1,1,0,0,1,0,0}, {1,1,1,1,1,1,1},
    {1,1,1,1,1,0,0}
};

const CRGB TEAM_A_COLOR = CRGB::Green;
const CRGB TEAM_B_COLOR = CRGB::Blue;

const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>ESP32 Scoreboard</title>
  <style>
    :root{color-scheme:dark;font-family:system-ui,sans-serif}
    *{box-sizing:border-box}
    body{margin:0;min-height:100vh;display:grid;place-items:center;padding:1rem;background:#08111f;color:#eef4ff}
    main{width:min(96vw,800px)}
    h1{text-align:center;color:#9db8df;font-size:1.1rem;letter-spacing:.16em;text-transform:uppercase}
    .teams{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:1rem}
    .card{padding:1.5rem;border:1px solid #263650;border-radius:24px;background:#101c2e;text-align:center;box-shadow:0 18px 60px #0008}
    .name{margin:0;color:#b9c9df;font-size:1.15rem}
    .score{font:700 clamp(5rem,20vw,9rem)/1 ui-monospace,monospace;margin:1rem 0}
    #score-a{color:#45dc7d;text-shadow:0 0 25px #45dc7d66}
    #score-b{color:#4f95ff;text-shadow:0 0 25px #4f95ff66}
    .controls{display:grid;grid-template-columns:1fr 1fr;gap:.75rem}
    button{min-height:68px;border:0;border-radius:15px;font-size:2rem;font-weight:700;color:white;background:#2764d7;cursor:pointer;touch-action:manipulation}
    button:active{transform:scale(.97)}
    .reset{grid-column:1/-1;background:#38465d;font-size:1rem}
    #status{text-align:center;height:1.2rem;color:#91a4c2}
    @media(max-width:560px){.teams{grid-template-columns:1fr}.score{font-size:7rem}}
  </style>
</head>
<body>
<main>
  <h1>ESP32 Scoreboard</h1>
  <div class="teams">
    <section class="card">
      <h2 class="name">Team A</h2><div class="score" id="score-a">00</div>
      <div class="controls">
        <button onclick="changeScore('a','decrement')" aria-label="Decrease Team A score">&minus;</button>
        <button onclick="changeScore('a','increment')" aria-label="Increase Team A score">+</button>
        <button class="reset" onclick="changeScore('a','reset')">Reset Team A</button>
      </div>
    </section>
    <section class="card">
      <h2 class="name">Team B</h2><div class="score" id="score-b">00</div>
      <div class="controls">
        <button onclick="changeScore('b','decrement')" aria-label="Decrease Team B score">&minus;</button>
        <button onclick="changeScore('b','increment')" aria-label="Increase Team B score">+</button>
        <button class="reset" onclick="changeScore('b','reset')">Reset Team B</button>
      </div>
    </section>
  </div>
  <p id="status">Connected</p>
</main>
<script>
const a=document.getElementById('score-a'),b=document.getElementById('score-b'),status=document.getElementById('status');
const twoDigits=value=>String(value).padStart(2,'0');
async function request(path,options){
  try{const response=await fetch(path,options);if(!response.ok)throw Error();const data=await response.json();a.textContent=twoDigits(data.teamA);b.textContent=twoDigits(data.teamB);status.textContent='Connected'}
  catch(error){status.textContent='Connection lost'}
}
function changeScore(team,action){request('/api/'+team+'/'+action,{method:'POST'})}
request('/api/scores');setInterval(()=>request('/api/scores'),2000);
</script>
</body>
</html>
)HTML";

void drawDigit(uint8_t position, uint8_t value, const CRGB &color)
{
    const uint16_t digitStart = position * PIXELS_PER_DIGIT;
    for (uint8_t segment = 0; segment < SEGMENTS_PER_DIGIT; ++segment) {
        const CRGB segmentColor = DIGIT_SEGMENTS[value][segment] ? color : CRGB::Black;
        const uint16_t segmentStart = digitStart + segment * PIXELS_PER_SEGMENT;
        for (uint8_t pixel = 0; pixel < PIXELS_PER_SEGMENT; ++pixel) {
            leds[segmentStart + pixel] = segmentColor;
        }
    }
}

void refreshDisplay()
{
    drawDigit(TEAM_A_TENS, teamAScore % 10, TEAM_A_COLOR);
    //drawDigit(TEAM_A_ONES, teamAScore % 10, TEAM_A_COLOR);
    //drawDigit(TEAM_B_TENS, teamBScore / 10, TEAM_B_COLOR);
    //drawDigit(TEAM_B_ONES, teamBScore % 10, TEAM_B_COLOR);
    FastLED.show();
}

void sendScores()
{
    char json[40];
    snprintf(json, sizeof(json), "{\"teamA\":%d,\"teamB\":%d}", teamAScore, teamBScore);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
}

int clampScore(int value)
{
    return constrain(value, SCORE_MIN, SCORE_MAX);
}

void changeScore(int &score, int delta, bool reset)
{
    score = reset ? 0 : clampScore(score + delta);
    refreshDisplay();
    sendScores();
}

void registerWebRoutes()
{
    server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
    server.on("/api/scores", HTTP_GET, sendScores);
    server.on("/api/a/increment", HTTP_POST, []() { changeScore(teamAScore, 1, false); });
    server.on("/api/a/decrement", HTTP_POST, []() { changeScore(teamAScore, -1, false); });
    server.on("/api/a/reset", HTTP_POST, []() { changeScore(teamAScore, 0, true); });
    server.on("/api/b/increment", HTTP_POST, []() { changeScore(teamBScore, 1, false); });
    server.on("/api/b/decrement", HTTP_POST, []() { changeScore(teamBScore, -1, false); });
    server.on("/api/b/reset", HTTP_POST, []() { changeScore(teamBScore, 0, true); });
    server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
}
} // namespace

void setup()
{
    Serial.begin(115200);

    FastLED.addLeds<NEOPIXEL, DATA_PIN>(leds, NUM_LEDS);
    FastLED.setBrightness(BRIGHTNESS);
    FastLED.clear(true);
    refreshDisplay();

    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(WIFI_SSID, WIFI_PASSWORD)) {
        Serial.println("Failed to start Wi-Fi access point");
        return;
    }

    registerWebRoutes();
    server.begin();
    Serial.printf("Connect to %s and browse to http://%s\n", WIFI_SSID, WiFi.softAPIP().toString().c_str());
}

void loop()
{
    server.handleClient();
    delay(2);
}
