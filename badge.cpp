#include <SPI.h>
#include <TFT_eSPI.h>

TFT_eSPI tft = TFT_eSPI();

// ---- Matrix Rain Config ----
#define CHAR_SIZE 2    // text size 2 for bigger chars
#define CHAR_WIDTH 12  // approx width in pixels for size 2 font (6*2)
#define CHAR_HEIGHT 16 // approx height in pixels for size 2 font

#define NUM_COLS 20  // approx tft.width()/CHAR_WIDTH for 240px width

char matrixChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789@#$%&*";
int charLen = sizeof(matrixChars) - 1;

struct Drop {
  int x;      // x position in pixels
  int y;      // y position in pixels
  int speed;  // vertical speed in pixels per frame
};

Drop drops[NUM_COLS];

// ---- CVE Data ----
struct Vuln {
  String cve;
  String name;
  float rating;
};

Vuln vulns[] = {
  {"CVE-2025-1337", "Coffee Overflow", 9.1},
  {"CVE-2025-0420", "Hash Brown", 8.8},
  {"CVE-2025-6666", "Daemon Doodle", 9.3},
  {"CVE-2025-9001", "Null Puppy Buffer", 8.2},
  {"CVE-2025-7777", "Fork Bombe", 9.8},
  {"CVE-2025-3141", "PiRate Attack", 8.5},
  {"CVE-2025-2222", "Crypto Kitty", 9.0},
  {"CVE-2025-8888", "Seg Faulty Tower", 9.6}
};

unsigned long lastSwitch = 0;
int vulnIndex = 0;

// Timing constants
const unsigned long cveDisplayTime = 30000;  // 30 seconds CVE display for readability
const unsigned long rainDisplayTime = 15000; // 15 seconds matrix rain

// Mode states
enum Mode { MATRIX, CVE };
Mode currentMode = MATRIX;

// Background color fading state for matrix rain
uint8_t bgHue = 0;

void hsvToRgb(uint8_t h, uint8_t s, uint8_t v, uint8_t &r, uint8_t &g, uint8_t &b) {
  uint8_t region = h / 43;
  uint8_t remainder = (h - (region * 43)) * 6;

  uint8_t p = (v * (255 - s)) >> 8;
  uint8_t q = (v * (255 - ((s * remainder) >> 8))) >> 8;
  uint8_t t = (v * (255 - ((s * (255 - remainder)) >> 8))) >> 8;

  switch(region) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
  }
}

void initMatrix() {
  for (int i = 0; i < NUM_COLS; i++) {
    drops[i].x = i * CHAR_WIDTH;
    drops[i].y = random(-tft.height(), 0);
    drops[i].speed = random(5, 14);
  }
}

void drawMatrix() {
  uint8_t r, g, b;
  hsvToRgb(bgHue, 150, 50, r, g, b);
  uint16_t bgColor = tft.color565(r, g, b);
  tft.fillScreen(bgColor);
  bgHue += 1;
  if (bgHue > 255) bgHue = 0;

  tft.setTextFont(1);
  tft.setTextSize(CHAR_SIZE);

  for (int i = 0; i < NUM_COLS; i++) {
    int colX = drops[i].x;
    int colY = drops[i].y;

    if (colY > 0 && colY < tft.height()) {
      tft.setTextColor(TFT_GREEN, bgColor);
      char leadChar = matrixChars[random(0, charLen)];
      tft.drawChar(leadChar, colX, colY, CHAR_SIZE);
    }

    for (int trailStep = 1; trailStep <= 5; trailStep++) {
      int yPos = colY - trailStep * CHAR_HEIGHT;
      if (yPos < 0) break;

      uint16_t trailColor = trailStep < 3 ? TFT_WHITE : TFT_DARKGREY;
      tft.setTextColor(trailColor, bgColor);

      char trailChar = matrixChars[random(0, charLen)];
      tft.drawChar(trailChar, colX, yPos, CHAR_SIZE);
    }

    int erasePos = colY - 6 * CHAR_HEIGHT;
    if (erasePos >= 0) {
      tft.setTextColor(bgColor, bgColor);
      tft.drawChar(' ', colX, erasePos, CHAR_SIZE);
    }

    drops[i].y += drops[i].speed;
    if (drops[i].y > tft.height()) {
      drops[i].y = random(-40, 0);
      drops[i].speed = random(5, 14);
    }
  }
}

void drawWrappedText(String text, int x, int y, int maxWidth, uint8_t size, uint16_t color, uint16_t bg) {
  tft.setTextColor(color, bg);
  tft.setTextSize(size);
  int lineHeight = 12 * size;
  int cursorY = y;

  int start = 0;
  while (start < text.length()) {
    int len = 0;
    int lastSpace = -1;
    while (start + len < text.length()) {
      char c = text.charAt(start + len);
      if (c == ' ') lastSpace = len;

      String sub = text.substring(start, start + len + 1);
      int w = tft.textWidth(sub);
      if (w > maxWidth) break;

      len++;
    }
    if (len == 0) len = 1;
    if (lastSpace != -1 && lastSpace < len) {
      len = lastSpace;
    }
    String line = text.substring(start, start + len);
    tft.drawString(line, x, cursorY);
    cursorY += lineHeight;
    start += len;
    while (start < text.length() && text.charAt(start) == ' ') start++;
  }
}

void drawCVEOverlay(Vuln v) {
  tft.fillScreen(TFT_WHITE);

  // DEFCON banner with extra vertical space below
  tft.setTextColor(TFT_BLACK, TFT_WHITE);
  tft.setTextSize(3);
  int bannerW = tft.textWidth("DEFCON");
  tft.drawString("DEFCON", (tft.width() - bannerW) / 2, 0);

  // Starting Y coordinate reduced by ~20% (from 40 to 32)
  int startY = 32;

  // Static line of exclamation points below banner
  tft.fillRect(10, startY + 25, tft.width() - 20, 20, TFT_WHITE);
  tft.setTextColor(TFT_RED, TFT_WHITE);
  tft.setTextSize(3);
  tft.drawString("!!!!!!!!!!!!!!!", 10, startY + 20);

  // CVE label and text
  tft.setTextSize(2);
  tft.setTextColor(TFT_BLUE, TFT_WHITE);
  tft.drawString("CVE:", 10, startY + 48);
  drawWrappedText(v.cve, 10, startY + 68, tft.width() - 20, 2, TFT_BLACK, TFT_WHITE);

  // Vuln label and text
  tft.drawString("Vuln:", 10, startY + 100);
  drawWrappedText(v.name, 10, startY + 120, tft.width() - 20, 2, TFT_BLACK, TFT_WHITE);

  // Add buffer for severity, shift it down
  int severityY = startY + 120 + (12 * 2 * 2); // 12px line height * size 2 * 2 lines buffer

  // Severity rating at bottom after Vuln info
  tft.setTextColor(TFT_BLACK, TFT_WHITE);
  tft.drawString("Severity: " + String(v.rating, 1), 10, severityY);
}

void nextMode() {
  if (currentMode == MATRIX) {
    vulnIndex = random(0, sizeof(vulns) / sizeof(vulns[0]));
    currentMode = CVE;
    tft.fillScreen(TFT_WHITE);
    drawCVEOverlay(vulns[vulnIndex]);
    lastSwitch = millis();
  } else {
    currentMode = MATRIX;
    initMatrix();
    lastSwitch = millis();
  }
}

void setup() {
  tft.init();
  tft.setRotation(2);
  randomSeed(analogRead(0));
  initMatrix();
  currentMode = MATRIX;
  lastSwitch = millis();
}

void loop() {
  unsigned long now = millis();

  if (currentMode == MATRIX) {
    drawMatrix();
    if (now - lastSwitch > rainDisplayTime) {
      nextMode();
    }
  } else if (currentMode == CVE) {
    // No redraw here! Just wait
    if (now - lastSwitch > cveDisplayTime) {
      nextMode();
    }
  }
}
