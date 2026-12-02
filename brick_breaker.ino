
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------------- PANTALLA ----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SSD1306 display(
  SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET
);

// ---------------- CONEXIONES ----------------
#define POT_PIN A0
#define BTN_START 2
#define BTN_EXIT 3

// ---------------- ESTADOS ----------------
enum GameState {
  MENU,
  PLAYING,
  LOST,
  VICTORY,
  EXITED
};

GameState state = MENU;

// ---------------- JUEGO ----------------
const int COLS = 8;
const int MAX_ROWS = 6;

const int BRICK_W = 14;
const int BRICK_H = 5;
const int BRICK_GAP = 2;

bool bricks[MAX_ROWS][COLS];

int level = 1;
int score = 0;
int totalBricks = 0;
int destroyedBricks = 0;

// ---------------- PELOTA ----------------
float ballX = 64;
float ballY = 40;
float ballDX = 1.3;
float ballDY = -1.3;

const int BALL_RADIUS = 2;

// ---------------- PLATAFORMA ----------------
int paddleX = 50;
const int PADDLE_Y = 58;
const int PADDLE_W = 25;
const int PADDLE_H = 3;

// ---------------- BOTONES ----------------
bool lastStart = HIGH;
bool lastExit = HIGH;

unsigned long startTime = 0;
unsigned long exitTime = 0;

const unsigned long debounce = 40;

// ---------------- VELOCIDAD ----------------
unsigned long previousFrame = 0;
unsigned long frameInterval = 25;

// ---------------- CONFIGURAR NIVEL ----------------
void createLevel() {

  int rows = level + 1;

  if (rows > MAX_ROWS) {
    rows = MAX_ROWS;
  }

  totalBricks = rows * COLS;
  destroyedBricks = 0;

  for (int r = 0; r < MAX_ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      bricks[r][c] = (r < rows);
    }
  }

  // Posición inicial de la pelota
  ballX = 64;
  ballY = 43;

  // Velocidad progresiva por nivel
  float speed = 1.4 + (level * 0.35);

  ballDX = speed;
  ballDY = -speed;

  paddleX = 50;
}

// ---------------- INICIAR PARTIDA ----------------
void startGame() {

  score = 0;
  level = 1;

  createLevel();

  state = PLAYING;

  display.clearDisplay();
}

// ---------------- SIGUIENTE NIVEL ----------------
void nextLevel() {

  level++;

  if (level > 5) {
    state = VICTORY;
    return;
  }

  createLevel();
}

// ---------------- BOTONES ----------------
bool readButton(int pin, bool &lastState,
                unsigned long &lastTime) {

  bool reading = digitalRead(pin);

  if (reading != lastState) {
    lastTime = millis();
  }

  bool pressed = false;

  if ((millis() - lastTime) > debounce) {

    static bool stableStart = HIGH;
    static bool stableExit = HIGH;

    bool &stable = (pin == BTN_START)
                   ? stableStart : stableExit;

    if (reading != stable) {
      stable = reading;

      if (stable == LOW) {
        pressed = true;
      }
    }
  }

  lastState = reading;

  return pressed;
}

// ---------------- DIBUJAR MENÚ ----------------
void drawMenu() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(12, 5);
  display.println("BRICK");

  display.setCursor(12, 24);
  display.println("BREAKER");

  display.setTextSize(1);
  display.setCursor(13, 48);
  display.println("START: JUGAR");

  display.display();
}

// ---------------- DIBUJAR BLOQUES ----------------
void drawBricks() {

  int rows = level + 1;

  if (rows > MAX_ROWS) {
    rows = MAX_ROWS;
  }

  for (int r = 0; r < rows; r++) {

    for (int c = 0; c < COLS; c++) {

      if (bricks[r][c]) {

        int x = 2 + c * (BRICK_W + BRICK_GAP);
        int y = 13 + r * (BRICK_H + 2);

        display.fillRect(
          x, y, BRICK_W, BRICK_H, SSD1306_WHITE
        );
      }
    }
  }
}

// ---------------- ACTUALIZAR PARTIDA ----------------
void updateGame() {

  // Movimiento de la plataforma
  int potValue = analogRead(POT_PIN);

  paddleX = map(
    potValue, 0, 1023, 0, SCREEN_WIDTH - PADDLE_W
  );

  // Movimiento de la pelota
  ballX += ballDX;
  ballY += ballDY;

  // Pared izquierda y derecha
  if (ballX <= BALL_RADIUS) {
    ballX = BALL_RADIUS;
    ballDX = abs(ballDX);
  }

  if (ballX >= SCREEN_WIDTH - BALL_RADIUS) {
    ballX = SCREEN_WIDTH - BALL_RADIUS;
    ballDX = -abs(ballDX);
  }

  // Pared superior
  if (ballY <= BALL_RADIUS + 10) {
    ballY = BALL_RADIUS + 10;
    ballDY = abs(ballDY);
  }

  // Colisión con la plataforma
  if (ballDY > 0 &&
      ballY + BALL_RADIUS >= PADDLE_Y &&
      ballY - BALL_RADIUS <= PADDLE_Y + PADDLE_H &&
      ballX >= paddleX - BALL_RADIUS &&
      ballX <= paddleX + PADDLE_W + BALL_RADIUS) {

    ballY = PADDLE_Y - BALL_RADIUS;

    // Dirección según el punto de impacto
    float hitPosition =
      (ballX - (paddleX + PADDLE_W / 2.0)) /
      (PADDLE_W / 2.0);

    ballDX = hitPosition * (1.5 + level * 0.3);

    if (ballDX > 3.5) ballDX = 3.5;
    if (ballDX < -3.5) ballDX = -3.5;

    ballDY = -abs(ballDY);
  }

  // La pelota cayó
  if (ballY > SCREEN_HEIGHT + BALL_RADIUS) {
    state = LOST;
    return;
  }

  // Colisión con bloques
  int rows = level + 1;

  if (rows > MAX_ROWS) {
    rows = MAX_ROWS;
  }

  for (int r = 0; r < rows; r++) {

    for (int c = 0; c < COLS; c++) {

      if (!bricks[r][c]) continue;

      int x = 2 + c * (BRICK_W + BRICK_GAP);
      int y = 13 + r * (BRICK_H + 2);

      if (ballX + BALL_RADIUS >= x &&
          ballX - BALL_RADIUS <= x + BRICK_W &&
          ballY + BALL_RADIUS >= y &&
          ballY - BALL_RADIUS <= y + BRICK_H) {

        bricks[r][c] = false;

        ballDY = -ballDY;

        score += 10;
        destroyedBricks++;

        // Solo destruir un bloque por actualización
        goto collisionFinished;
      }
    }
  }

  collisionFinished:

  // Todos los bloques destruidos
  if (destroyedBricks >= totalBricks) {
    nextLevel();
  }
}

// ---------------- DIBUJAR PARTIDA ----------------
void drawGame() {

  display.clearDisplay();

  // Puntuación y nivel
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.print("P:");
  display.print(score);

  display.setCursor(91, 0);
  display.print("N:");
  display.print(level);

  // Línea separadora
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  // Bloques
  drawBricks();

  // Pelota
  display.fillCircle(
    (int)ballX, (int)ballY,
    BALL_RADIUS, SSD1306_WHITE
  );

  // Plataforma
  display.fillRect(
    paddleX, PADDLE_Y,
    PADDLE_W, PADDLE_H,
    SSD1306_WHITE
  );

  display.display();
}

// ---------------- PANTALLAS FINALES ----------------
void drawLost() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(20, 8);
  display.println("PERDISTE");

  display.setTextSize(1);
  display.setCursor(27, 34);
  display.print("Puntos: ");
  display.println(score);

  display.setCursor(12, 51);
  display.println("START: REINICIAR");

  display.display();
}

void drawVictory() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(15, 8);
  display.println("GANASTE!");

  display.setTextSize(1);
  display.setCursor(25, 34);
  display.print("Puntos: ");
  display.println(score);

  display.setCursor(12, 51);
  display.println("START: REINICIAR");

  display.display();
}

void drawExited() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(10, 10);
  display.println("JUEGO");

  display.setCursor(10, 29);
  display.println("TERMINADO");

  display.setTextSize(1);
  display.setCursor(12, 53);
  display.println("START: VOLVER");

  display.display();
}

// ---------------- SETUP ----------------
void setup() {

  pinMode(BTN_START, INPUT_PULLUP);
  pinMode(BTN_EXIT, INPUT_PULLUP);

  if (!display.begin(
        SSD1306_SWITCHCAPVCC, 0x3C)) {

    while (true) {
      // Detener si no se detecta la pantalla
    }
  }

  display.clearDisplay();
  display.display();

  drawMenu();
}

// ---------------- LOOP ----------------
void loop() {

  bool startPressed = readButton(
    BTN_START, lastStart, startTime
  );

  bool exitPressed = readButton(
    BTN_EXIT, lastExit, exitTime
  );

  // Botón de terminar
  if (exitPressed && state == PLAYING) {
    state = EXITED;
    drawExited();
  }

  // Botón de inicio
  if (startPressed) {

    if (state == MENU ||
        state == LOST ||
        state == VICTORY ||
        state == EXITED) {

      startGame();
      previousFrame = millis();
    }
  }

  // Actualizar y dibujar
  if (state == PLAYING) {

    if (millis() - previousFrame >= frameInterval) {

      previousFrame = millis();

      updateGame();

      if (state == PLAYING) {
        drawGame();
      }
    }
  }

  // Mostrar pantallas
  if (state == MENU) {
    static bool menuDrawn = false;

    if (!menuDrawn) {
      drawMenu();
      menuDrawn = true;
    }

    if (startPressed) menuDrawn = false;
  }

  if (state == LOST) {
    static bool lostDrawn = false;

    if (!lostDrawn) {
      drawLost();
      lostDrawn = true;
    }

    if (startPressed) lostDrawn = false;
  }

  if (state == VICTORY) {
    static bool victoryDrawn = false;

    if (!victoryDrawn) {
      drawVictory();
      victoryDrawn = true;
    }

    if (startPressed) victoryDrawn = false;
  }

  if (state == EXITED) {
    static bool exitDrawn = false;

    if (!exitDrawn) {
      drawExited();
      exitDrawn = true;
    }

    if (startPressed) exitDrawn = false;
  }
}
