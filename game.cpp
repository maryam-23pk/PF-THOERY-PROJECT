// ============================================================
//  game.cpp  -  Rush Hour Game
//  Build: make      Run: ./game
//  Uses the drawing library in util.h / util.cpp (unchanged)
// ============================================================
#include "util.h"
#include <iostream>
#include <string>
#include <fstream>
#include <cstdlib>

using namespace std;

// Note: some names in the util.h colour table are shifted, so the names used
// below were chosen by the colour they actually draw.

// ---------------- Settings ----------------
const int COLS = 25, ROWS = 19, CELL = 40, OFF = 10;
const int NCARS = 6, NOBS = 14, NFUEL = 2, TOP = 5;
const int GAME_SECONDS = 180, WIN_SCORE = 100, MAX_FUEL = 200;

// ---------------- Game state ----------------
enum State { NAME, ROLE, PLAYING, PAUSED, OVER };
State state = NAME;

struct Point { int x, y; };
struct Car   { int x, y, dir; };

Point player, client, drop, obstacle[NOBS], fuelPump[NFUEL];
Car cars[NCARS];
string playerName = "", message = "";
bool delivery = false;   // false = taxi, true = delivery
bool carrying = false;
int score, money, fuel, jobs, ticks;

string bestName[TOP];
int bestScore[TOP];

const int DX[4] = {1, -1, 0, 0};
const int DY[4] = {0, 0, 1, -1};

// ---------------- Helpers ----------------
bool isBuilding(int x, int y) {
    return (x % 4 == 1 || x % 4 == 2) && (y % 4 == 1 || y % 4 == 2);
}

bool isRoad(int x, int y) {
    return x >= 0 && x < COLS && y >= 0 && y < ROWS && !isBuilding(x, y);
}

int dist(int x1, int y1, int x2, int y2) {
    return abs(x1 - x2) + abs(y1 - y2);
}

bool isSolid(int x, int y) {          // obstacles and fuel pumps
    for (int i = 0; i < NOBS; i++)
        if (obstacle[i].x == x && obstacle[i].y == y) return true;
    for (int i = 0; i < NFUEL; i++)
        if (fuelPump[i].x == x && fuelPump[i].y == y) return true;
    return false;
}

int carAt(int x, int y) {
    for (int i = 0; i < NCARS; i++)
        if (cars[i].x == x && cars[i].y == y) return i;
    return -1;
}

Point randomFree() {
    Point p;
    do {
        p.x = GetRandInRange(0, COLS);
        p.y = GetRandInRange(0, ROWS);
    } while (!isRoad(p.x, p.y) || isSolid(p.x, p.y) || carAt(p.x, p.y) >= 0
             || dist(p.x, p.y, player.x, player.y) < 4);
    return p;
}

// Keeps solid things apart so they can never block a road completely
Point randomSpaced() {
    Point p;
    bool close;
    do {
        p = randomFree();
        close = false;
        for (int i = 0; i < NOBS; i++)
            if (abs(obstacle[i].x - p.x) <= 2 && abs(obstacle[i].y - p.y) <= 2) close = true;
        for (int i = 0; i < NFUEL; i++)
            if (abs(fuelPump[i].x - p.x) <= 2 && abs(fuelPump[i].y - p.y) <= 2) close = true;
    } while (close);
    return p;
}

// ---------------- Leaderboard ----------------
void loadScores() {
    for (int i = 0; i < TOP; i++) { bestName[i] = "---"; bestScore[i] = 0; }
    ifstream in("highscores.txt");
    for (int i = 0; i < TOP; i++) {
        string n;
        int s;
        if (!(in >> n >> s)) break;
        bestName[i] = n;
        bestScore[i] = s;
    }
}

void saveScore() {
    for (int i = 0; i < TOP; i++) {
        if (score > bestScore[i]) {
            for (int j = TOP - 1; j > i; j--) {
                bestName[j] = bestName[j - 1];
                bestScore[j] = bestScore[j - 1];
            }
            bestName[i] = playerName;
            bestScore[i] = score;
            break;
        }
    }
    ofstream out("highscores.txt");
    for (int i = 0; i < TOP; i++)
        out << bestName[i] << " " << bestScore[i] << endl;
}

void endGame(string why) {
    message = why;
    state = OVER;
    saveScore();
}

// ---------------- Setup ----------------
void startGame() {
    player.x = 0; player.y = 0;
    score = 0; money = 30; fuel = 150; jobs = 0; ticks = 0;
    carrying = false;

    for (int i = 0; i < NOBS; i++)  obstacle[i] = {-9, -9};
    for (int i = 0; i < NFUEL; i++) fuelPump[i] = {-9, -9};
    for (int i = 0; i < NCARS; i++) cars[i] = {-9, -9, 0};

    for (int i = 0; i < NFUEL; i++) fuelPump[i] = randomSpaced();
    for (int i = 0; i < NOBS; i++)  obstacle[i] = randomSpaced();
    for (int i = 0; i < NCARS; i++) {
        Point p = randomFree();
        cars[i] = {p.x, p.y, (int)GetRandInRange(0, 4)};
    }
    client = randomFree();
    message = "Get next to the customer and press SPACE";
    state = PLAYING;
}

// ---------------- Actions ----------------
void movePlayer(int dx, int dy) {
    int nx = player.x + dx, ny = player.y + dy;
    if (!isRoad(nx, ny) || fuel <= 0) return;

    if (isSolid(nx, ny)) {
        score -= 2;
        message = "Crash! Obstacle (-2)";
    } else if (carAt(nx, ny) >= 0) {
        score -= 3;
        message = "Crash! Another car (-3)";
    } else {
        player.x = nx;
        player.y = ny;
        fuel--;
    }
}

void pickOrDrop() {
    Point target = carrying ? drop : client;
    if (dist(player.x, player.y, target.x, target.y) > 1) {
        message = "Not close enough";
        return;
    }
    if (!carrying) {
        carrying = true;
        do { drop = randomFree(); } while (dist(drop.x, drop.y, client.x, client.y) < 8);
        message = "Picked up! Drive to the green mark and press SPACE";
    } else {
        carrying = false;
        jobs++;
        score += delivery ? 15 : 10;
        money += delivery ? 30 : 20;
        client = randomFree();
        message = "Job complete! New customer waiting";
        if (score >= WIN_SCORE) endGame("YOU WIN!");
    }
}

void refuel() {
    bool near = false;
    for (int i = 0; i < NFUEL; i++)
        if (dist(player.x, player.y, fuelPump[i].x, fuelPump[i].y) == 1) near = true;

    if (!near)                  message = "Go next to a pink fuel pump";
    else if (money < 10)        message = "Not enough money ($10 needed)";
    else if (fuel >= MAX_FUEL)  message = "Tank is already full";
    else {
        money -= 10;
        fuel = min(fuel + 50, MAX_FUEL);
        message = "Refuelled (+50)";
    }
}

void checkFuel() {
    if (state != PLAYING || fuel > 0) return;
    for (int i = 0; i < NFUEL; i++)
        if (money >= 10 && dist(player.x, player.y, fuelPump[i].x, fuelPump[i].y) == 1) return;
    endGame("Out of fuel!");
}

void moveTraffic() {
    for (int i = 0; i < NCARS; i++) {
        Car &c = cars[i];
        if (GetRandInRange(0, 8) == 0) c.dir = GetRandInRange(0, 4);
        int nx = c.x + DX[c.dir], ny = c.y + DY[c.dir];
        bool hitsPlayer = (nx == player.x && ny == player.y);
        if (isRoad(nx, ny) && !isSolid(nx, ny) && carAt(nx, ny) < 0 && !hitsPlayer) {
            c.x = nx;
            c.y = ny;
        } else {
            c.dir = GetRandInRange(0, 4);
        }
    }
}

// ---------------- Drawing ----------------
int px(int x) { return OFF + x * CELL; }

void drawVehicle(int x, int y, float *body) {
    DrawRoundRect(px(x) + 4, px(y) + 10, 32, 20, body, 8);
    DrawCircle(px(x) + 11, px(y) + 9, 5, colors[BLACK]);
    DrawCircle(px(x) + 29, px(y) + 9, 5, colors[BLACK]);
    DrawSquare(px(x) + 14, px(y) + 18, 10, colors[WHITE]);
}

void drawCar();

void drawBoard() {
    for (int x = 0; x < COLS; x++)
        for (int y = 0; y < ROWS; y++) {
            DrawSquare(px(x), px(y), CELL, isBuilding(x, y) ? colors[SADDLE_BROWN] : colors[LIGHT_SEA_GREEN]);
            if (isBuilding(x, y)) DrawSquare(px(x) + 13, px(y) + 13, 14, colors[DARK_KHAKI]);
        }

    for (int i = 0; i < NOBS; i++) {
        int x = px(obstacle[i].x), y = px(obstacle[i].y);
        if (i % 2 == 0) {               // tree
            DrawSquare(x + 16, y + 4, 8, colors[CHOCOLATE]);
            DrawTriangle(x + 5, y + 12, x + 35, y + 12, x + 20, y + 37, colors[GREEN]);
        } else {                        // box
            DrawSquare(x + 8, y + 8, 24, colors[CHOCOLATE]);
        }
    }
    for (int i = 0; i < NFUEL; i++) {
        DrawRoundRect(px(fuelPump[i].x) + 8, px(fuelPump[i].y) + 4, 24, 32, colors[DEEP_PINK], 5);
        DrawString(px(fuelPump[i].x) + 14, px(fuelPump[i].y) + 14, "F", colors[BLACK]);
    }

    if (carrying) {
        DrawCircle(px(drop.x) + 20, px(drop.y) + 20, 17, colors[MEDIUM_SPRING_GREEN]);
        DrawCircle(px(drop.x) + 20, px(drop.y) + 20, 9, colors[LIGHT_SEA_GREEN]);
    } else if (delivery) {
        DrawSquare(px(client.x) + 10, px(client.y) + 10, 20, colors[WHITE]);
    } else {
        DrawCircle(px(client.x) + 20, px(client.y) + 30, 7, colors[WHITE]);
        DrawTriangle(px(client.x) + 10, px(client.y) + 4, px(client.x) + 30, px(client.y) + 4,
                     px(client.x) + 20, px(client.y) + 24, colors[WHITE]);
    }

    for (int i = 0; i < NCARS; i++) drawVehicle(cars[i].x, cars[i].y, colors[RED]);
    drawCar();
}

// Draws the player's taxi or delivery van
void drawCar() {
    drawVehicle(player.x, player.y, delivery ? colors[DEEP_SKY_BLUE] : colors[ORANGE]);
}

// Draws the whole screen, depending on the current state
void GameDisplay() {
    glClearColor(0.0, 0.0, 0.0, 1.0);
    glClear(GL_COLOR_BUFFER_BIT);

    if (state == NAME) {
        DrawString(430, 600, "RUSH HOUR", colors[ORANGE]);
        DrawString(330, 500, "Type your name and press ENTER:", colors[WHITE]);
        DrawString(430, 450, playerName + "_", colors[MEDIUM_SPRING_GREEN]);
    } else if (state == ROLE) {
        DrawString(400, 550, "Choose your job", colors[WHITE]);
        DrawString(400, 480, "T  -  Taxi driver", colors[ORANGE]);
        DrawString(400, 440, "D  -  Delivery driver", colors[DEEP_SKY_BLUE]);
    } else if (state == OVER) {
        DrawString(430, 650, message, colors[ORANGE]);
        DrawString(400, 600, playerName + "'s score: " + Num2Str(score), colors[WHITE]);
        DrawString(430, 520, "LEADERBOARD", colors[MEDIUM_SPRING_GREEN]);
        for (int i = 0; i < TOP; i++) {
            DrawString(390, 480 - i * 35, Num2Str(i + 1) + ". " + bestName[i], colors[WHITE]);
            DrawString(600, 480 - i * 35, Num2Str(bestScore[i]), colors[WHITE]);
        }
        DrawString(360, 250, "R - play again     Esc - quit", colors[WHITE]);
    } else {
        drawBoard();
        int left = GAME_SECONDS - ticks / 10;
        DrawString(20, 815, "Score: " + Num2Str(score) + "    Money: $" + Num2Str(money)
                   + "    Fuel: " + Num2Str(fuel) + "    Jobs: " + Num2Str(jobs)
                   + "    Time: " + Num2Str(left), colors[WHITE]);
        DrawString(20, 785, state == PAUSED ? string("PAUSED - press P") : message, colors[ORANGE]);
        DrawString(720, 785, "SPACE  F=fuel  P=pause", colors[WHITE]);
    }
    glutSwapBuffers();
}

// ---------------- Input ----------------
void NonPrintableKeys(int key, int x, int y) {
    if (state != PLAYING) return;
    if (key == GLUT_KEY_LEFT)       movePlayer(-1, 0);
    else if (key == GLUT_KEY_RIGHT) movePlayer(1, 0);
    else if (key == GLUT_KEY_UP)    movePlayer(0, 1);
    else if (key == GLUT_KEY_DOWN)  movePlayer(0, -1);
    checkFuel();
    glutPostRedisplay();
}

void PrintableKeys(unsigned char key, int x, int y) {
    if (key == KEY_ESC) exit(0);

    if (state == NAME) {
        if (key == 13 && !playerName.empty()) state = ROLE;
        else if (key == 8 && !playerName.empty()) playerName.erase(playerName.size() - 1);
        else if (key > 32 && key < 127 && playerName.size() < 12) playerName += (char)key;
    } else if (state == ROLE) {
        if (key == 't' || key == 'T') { delivery = false; startGame(); }
        if (key == 'd' || key == 'D') { delivery = true;  startGame(); }
    } else if (state == OVER) {
        if (key == 'r' || key == 'R') state = ROLE;
    } else if (key == 'p' || key == 'P') {
        state = (state == PAUSED) ? PLAYING : PAUSED;
    } else if (state == PLAYING) {
        if (key == ' ') pickOrDrop();
        if (key == 'f' || key == 'F') refuel();
        checkFuel();
    }
    glutPostRedisplay();
}

// Runs every 100 ms
void Timer(int unused) {
    if (state == PLAYING) {
        ticks++;
        if (ticks % 5 == 0) moveTraffic();
        if (ticks >= GAME_SECONDS * 10) endGame("Time's up!");
    }
    glutTimerFunc(100, Timer, 0);
    glutPostRedisplay();
}

void SetCanvasSize(int width, int height) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, width, 0, height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

int main(int argc, char* argv[]) {
    int windowWidth = 1020, windowHeight = 840;
    InitRandomizer();
    loadScores();
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowPosition(50, 50);
    glutInitWindowSize(windowWidth, windowHeight);
    glutCreateWindow("Rush Hour - Department of Computing");
    SetCanvasSize(windowWidth, windowHeight);
    glutDisplayFunc(GameDisplay);
    glutSpecialFunc(NonPrintableKeys);
    glutKeyboardFunc(PrintableKeys);
    glutTimerFunc(100, Timer, 0);
    glutMainLoop();
    return 0;
}
