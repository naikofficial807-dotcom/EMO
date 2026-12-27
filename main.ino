#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

/* ================= OLED ================= */
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

/* ================= PINS ================= */
#define TOUCH_PIN 4
#define BUZZER_PIN 23

/* ================= EMOTIONS ================= */
enum Emotion { IDLE, HAPPY, LOVE, ANGRY, SURPRISED, FIRE, SLEEP };
Emotion emotion = IDLE;
int touchReactionIndex = 0;

/* ================= TIMERS & STATE ================= */
unsigned long lastTouch = 0;
unsigned long lastBlink = 0;
unsigned long nextBlinkInterval = 3000;
unsigned long lastGazeChange = 0;
unsigned long lastFrame = 0;

bool lastTouchState = LOW;
bool isBlinking = false;
int blinkStep = 0;

/* ================= SMOOTH EYE PHYSICS ================= */
float curX = 0, curY = 0;       // Current gaze offset
float targetX = 0, targetY = 0; // Target gaze offset
int animFrame = 0;

/* ================= SETUP ================= */
void setup() {
  pinMode(TOUCH_PIN, INPUT);
  Serial.begin(115200);

  if (!display.begin(0x3C, true)) {
    Serial.println("SH1106 not found!");
    while (1);
  }

  // Buzzer PWM setup (ESP32 Core 3.x)
  ledcAttach(BUZZER_PIN, 2000, 8);

  randomSeed(analogRead(0));
  display.clearDisplay();
  display.display();
}

/* ================= LOOP ================= */
void loop() {
  handleTouch();

  unsigned long now = millis();
  unsigned long idleTime = now - lastTouch;

  // Auto state transitions after touch reactions
  if (emotion == FIRE || emotion == LOVE || emotion == ANGRY || emotion == SURPRISED) {
    if (idleTime > 4500) {
      emotion = HAPPY;
    }
  } else if (emotion == HAPPY) {
    if (idleTime > 7500) {
      emotion = IDLE;
    }
  } else if (emotion == IDLE) {
    if (idleTime > 15000) {
      emotion = SLEEP;
    }
  }

  // Run animation at ~30 FPS (every 33ms)
  if (now - lastFrame >= 33) {
    lastFrame = now;
    animFrame++;
    updateGaze();
    updateBlink();
    renderEmotion(emotion);
  }
}

/* ================= TOUCH HANDLER ================= */
void handleTouch() {
  bool touched = digitalRead(TOUCH_PIN);

  // Trigger only on rising edge (new tap)
  if (touched && !lastTouchState) {
    lastTouch = millis();
    isBlinking = false;

    // Cycle through expressive reactions on each tap
    Emotion reactions[] = { FIRE, LOVE, HAPPY, ANGRY, SURPRISED };
    emotion = reactions[touchReactionIndex];
    touchReactionIndex = (touchReactionIndex + 1) % 5;

    playSound(emotion);
  }
  lastTouchState = touched;
}

/* ================= NATURAL GAZE & BLINK ================= */
void updateGaze() {
  // Pick a new random place to look every 1.2 - 2.8 seconds
  if (millis() - lastGazeChange > (unsigned long)random(1200, 2800)) {
    targetX = random(-10, 11);
    targetY = random(-4, 5);
    lastGazeChange = millis();
  }

  // Smoothly glide toward target (lerp)
  curX += (targetX - curX) * 0.25;
  curY += (targetY - curY) * 0.25;
}

void updateBlink() {
  if (emotion != IDLE) {
    isBlinking = false;
    return;
  }

  if (!isBlinking && millis() - lastBlink > nextBlinkInterval) {
    isBlinking = true;
    blinkStep = 0;
    lastBlink = millis();
    nextBlinkInterval = random(2500, 5500);
  }

  if (isBlinking) {
    blinkStep++;
    if (blinkStep > 6) {
      isBlinking = false;
    }
  }
}

/* ================= HEADER TEXT ================= */
void drawName() {
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(55, 1);
  display.print("MOMO");
}

/* ================= MAIN RENDERER ================= */
void renderEmotion(Emotion e) {
  display.clearDisplay();
  drawName();

  int lx = 26 + (int)curX;
  int rx = 74 + (int)curX;
  int y  = 22 + (int)curY;

  switch (e) {
    case IDLE:
      drawIdleEyes(lx, rx, y);
      break;
    case HAPPY:
      drawHappyEyes(26, 74, 24);
      break;
    case LOVE:
      drawLoveEyes(26, 74, 22);
      break;
    case ANGRY:
      drawAngryEyes(lx, rx, y);
      break;
    case SURPRISED:
      drawSurprisedEyes(26, 74, 20);
      break;
    case FIRE:
      drawFireEyes(26, 74, 20);
      break;
    case SLEEP:
      drawSleepEyes(26, 74, 32);
      break;
  }

  display.display();
}

/* ================= 1. IDLE (ROUNDED EMO EYES) ================= */
void drawIdleEyes(int lx, int rx, int y) {
  int h = 28;
  int yOffset = 0;

  // Smooth squish-and-open blink
  if (isBlinking) {
    int blinkHeights[] = { 20, 10, 3, 3, 10, 20, 28 };
    h = blinkHeights[blinkStep];
    yOffset = (28 - h) / 2;
  }

  display.fillRoundRect(lx, y + yOffset, 28, h, 7, SH110X_WHITE);
  display.fillRoundRect(rx, y + yOffset, 28, h, 7, SH110X_WHITE);
}

/* ================= 2. HAPPY (CURVED ^ ^ ARCS) ================= */
void drawHappyEyes(int lx, int rx, int y) {
  // Subtle joyful bounce
  int bounce = (int)(sin(animFrame * 0.35) * 2.5);
  y += bounce;

  // Left & Right thick happy arcs using overlapping circles
  display.fillCircle(lx + 14, y + 14, 14, SH110X_WHITE);
  display.fillCircle(lx + 14, y + 20, 13, SH110X_BLACK);
  display.fillRect(lx - 2, y + 16, 34, 20, SH110X_BLACK);

  display.fillCircle(rx + 14, y + 14, 14, SH110X_WHITE);
  display.fillCircle(rx + 14, y + 20, 13, SH110X_BLACK);
  display.fillRect(rx - 2, y + 16, 34, 20, SH110X_BLACK);
}

/* ================= 3. LOVE (PULSING HEARTS) ================= */
void drawHeart(int cx, int cy, int s) {
  display.fillCircle(cx - s, cy - s / 2, s, SH110X_WHITE);
  display.fillCircle(cx + s, cy - s / 2, s, SH110X_WHITE);
  display.fillTriangle(cx - s * 2, cy - s / 4, cx + s * 2, cy - s / 4, cx, cy + s * 2, SH110X_WHITE);
}

void drawLoveEyes(int lx, int rx, int y) {
  int pulse = (animFrame % 12 < 6) ? 7 : 6;
  drawHeart(lx + 14, y + 14, pulse);
  drawHeart(rx + 14, y + 14, pulse);
}

/* ================= 4. ANGRY (SLANTED BROWS) ================= */
void drawAngryEyes(int lx, int rx, int y) {
  // Slight intense shake
  int shake = (animFrame % 2 == 0) ? -1 : 1;
  lx += shake;
  rx += shake;

  display.fillRoundRect(lx, y + 4, 28, 22, 6, SH110X_WHITE);
  display.fillRoundRect(rx, y + 4, 28, 22, 6, SH110X_WHITE);

  // Cut diagonal angry eyebrows out of the top inner corners
  display.fillTriangle(lx - 2, y, lx + 30, y, lx + 30, y + 14, SH110X_BLACK);
  display.fillTriangle(rx - 2, y, rx + 30, y, rx - 2, y + 14, SH110X_BLACK);
}

/* ================= 5. SURPRISED (WIDE EYES) ================= */
void drawSurprisedEyes(int lx, int rx, int y) {
  int r = 14 + (animFrame % 4 == 0 ? 1 : 0);
  display.fillCircle(lx + 14, y + 14, r, SH110X_WHITE);
  display.fillCircle(rx + 14, y + 14, r, SH110X_WHITE);

  // Small inner pupils
  display.fillCircle(lx + 14, y + 14, 4, SH110X_BLACK);
  display.fillCircle(rx + 14, y + 14, 4, SH110X_BLACK);
}

/* ================= 6. NATURAL FLICKERING FIRE EYES ================= */
void drawSingleFlame(int x, int y) {
  // Dynamic flicker offsets
  int mainTipX = x + 14 + random(-3, 4);
  int mainTipY = y - random(2, 8);
  int leftTipY = y + random(3, 9);
  int rightTipY = y + random(3, 9);

  // Rounded glowing flame base
  display.fillCircle(x + 14, y + 20, 12, SH110X_WHITE);

  // 3 flickering flame tongues
  display.fillTriangle(x + 2, y + 20, mainTipX, mainTipY, x + 26, y + 20, SH110X_WHITE);
  display.fillTriangle(x + 1, y + 22, x + 6 + random(-2, 2), leftTipY, x + 15, y + 20, SH110X_WHITE);
  display.fillTriangle(x + 13, y + 20, x + 22 + random(-2, 2), rightTipY, x + 27, y + 22, SH110X_WHITE);

  // Inner dark core for depth & natural fire look
  int innerTipY = y + 11 + random(-2, 3);
  display.fillCircle(x + 14, y + 23, 5, SH110X_BLACK);
  display.fillTriangle(x + 9, y + 23, x + 14 + random(-2, 3), innerTipY, x + 19, y + 23, SH110X_BLACK);

  // Rising pixel sparks
  int sparkY1 = y - ((animFrame * 2) % 10);
  int sparkY2 = y - (((animFrame * 2) + 5) % 10);
  display.fillRect(x + 8 + random(-1, 2), sparkY1, 2, 2, SH110X_WHITE);
  display.fillRect(x + 20 + random(-1, 2), sparkY2, 2, 2, SH110X_WHITE);
}

void drawFireEyes(int lx, int rx, int y) {
  drawSingleFlame(lx, y);
  drawSingleFlame(rx, y);
}

/* ================= 7. SLEEP (BREATHING + Zzz) ================= */
void drawSleepEyes(int lx, int rx, int y) {
  int breathe = (int)(sin(animFrame * 0.1) * 1.5);

  // Closed sleepy lines
  display.fillRoundRect(lx, y + breathe, 28, 5, 2, SH110X_WHITE);
  display.fillRoundRect(rx, y + breathe, 28, 5, 2, SH110X_WHITE);

  // Floating Zzz animation
  int zOffset = (animFrame / 3) % 14;
  display.setTextSize(1);
  display.setCursor(104, 28 - zOffset);
  display.print("z");
  if (zOffset > 5) {
    display.setCursor(112, 22 - zOffset);
    display.print("Z");
  }
}

/* ================= EMO-STYLE SOUNDS ================= */
void playSound(Emotion e) {
  if (e == FIRE) {
    // Rising energetic Whoosh
    for (int f = 600; f < 2200; f += 250) {
      ledcWriteTone(BUZZER_PIN, f);
      delay(25);
    }
  } else if (e == LOVE || e == HAPPY) {
    // Cheerful double chirp
    ledcWriteTone(BUZZER_PIN, 1200); delay(60);
    ledcWriteTone(BUZZER_PIN, 1600); delay(60);
    ledcWriteTone(BUZZER_PIN, 2000); delay(80);
  } else if (e == ANGRY) {
    // Low grumpy buzz
    ledcWriteTone(BUZZER_PIN, 300); delay(90);
    ledcWriteTone(BUZZER_PIN, 220); delay(120);
  } else if (e == SURPRISED) {
    // Quick upward pop
    for (int f = 800; f < 2400; f += 400) {
      ledcWriteTone(BUZZER_PIN, f);
      delay(20);
    }
  }
  ledcWriteTone(BUZZER_PIN, 0);
}