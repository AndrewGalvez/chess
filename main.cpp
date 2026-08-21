#include <raylib.h>
#include <raymath.h>
#include <unordered_map>

enum PlayerTurn { TURN_BLACK, TURN_WHITE };

struct BoardCoordinates {
  int x;
  int y;

  BoardCoordinates(int y, int x) : x(x), y(y) {}
};

struct PieceMovementAnimation {
  BoardCoordinates start;
  BoardCoordinates end;
  int frame;
  int piece;

  PieceMovementAnimation(BoardCoordinates start, BoardCoordinates end,
                         int frame, int piece)
      : start(start), end(end), frame(frame), piece(piece) {}
};

BoardCoordinates getMousedOverSquare() {
  Vector2 mpos = GetMousePosition();
  return BoardCoordinates((mpos.y - ((int)mpos.y % 100)) / 100,
                          (mpos.x - ((int)mpos.x % 100)) / 100);
}

float easeInOut(float t) { return t * t * (3.0f - 2.0f * t); }

// t is in [0, 1] - overall animation progress
// riseEnd:  point where the "increase" phase ends (e.g. 0.1)
// fallStart: point where the "decrease" phase begins (e.g. 0.9)
// Returns a value in [0, 1]: 0 at start, 1 during the plateau, back to 0 at end
float trapezoidEase(float t, float riseEnd = 0.1f, float fallStart = 0.9f) {
  t = Clamp(t, 0.0f, 1.0f);

  if (t < riseEnd) {
    float p = t / riseEnd;
    return p * p * (3.0f - 2.0f * p); // smoothstep: 0 -> 1
  } else if (t > fallStart) {
    float p = (t - fallStart) / (1.0f - fallStart);
    float s = p * p * (3.0f - 2.0f * p);
    return 1.0f - s; // smoothstep: 1 -> 0
  } else {
    return 1.0f; // plateau
  }
}
int main() {
  InitWindow(800, 800, "chess");
  SetTargetFPS(60);

  // negatives are black
  // (1) pawn, (2) knight, (3)bishop, (4) rook, (5) queen, (6) king
  // white at bottom

  // clang-format off
  
  int board[8][8] = {
    {-4,-2,-3,-5,-6,-3,-2,-4}, 
    {-1,-1,-1,-1,-1,-1,-1,-1}, 
    {0,0,0,0,0,0,0,0}, 
    {0,0,0,0,0,0,0,0}, 
    {0,0,0,0,0,0,0,0}, 
    {0,0,0,0,0,0,0,0}, 
    {1,1,1,1,1,1,1,1}, 
    {4,2,3,5,6,3,2,4}
  };


  std::unordered_map<int, Texture2D> piece_textures = 
  {
    {1, LoadTexture("pawn.png")},
    {-1, LoadTexture("pawn1.png")},
    {2, LoadTexture("knight.png")},
    {-2, LoadTexture("knight1.png")},
    {3, LoadTexture("bishop.png")},
    {-3, LoadTexture("bishop1.png")},
    {4, LoadTexture("rook.png")},
    {-4, LoadTexture("rook1.png")},
    {5, LoadTexture("queen.png")},
    {-5, LoadTexture("queen1.png")},
    {6, LoadTexture("king.png")},
    {-6, LoadTexture("king1.png")}
  }
  ;

  // clang-format on

  PlayerTurn turn = TURN_WHITE;

  BoardCoordinates selection(6, -1);

  PieceMovementAnimation anim({0, 0}, {0, 0}, 0, 0);
  bool animating = false;

  while (!WindowShouldClose()) {
    BeginDrawing();
    ClearBackground(WHITE);
    for (int row = 0; row < 8; row++) {
      for (int col = 0; col < 8; col++) {
        Color color;
        if ((row + col) % 2 == 1)
          color = BROWN;
        else
          color = WHITE;

        DrawRectangle(row * 100, col * 100, 100, 100, color);
        if (row == selection.x && col == selection.y)
          DrawRectangle(selection.x * 100, selection.y * 100, 100, 100,
                        ColorAlpha(BLUE, 0.2));

        if (board[col][row] != 0) {
          DrawTexturePro(piece_textures[board[col][row]], {0, 0, 42, 42},
                         {row * 100.0f + 5, col * 100.0f + 5, 90, 90}, {0, 0},
                         0.0f, WHITE);
        }
      }
    }

    if (animating) {
      float t = easeInOut(anim.frame / 100.0f);
      float scale_t = trapezoidEase(t);
      float size = 90 + (10 * scale_t);

      DrawTexturePro(piece_textures[anim.piece], {0, 0, 42, 42},
                     {Lerp(anim.start.x * 100.0f, anim.end.x * 100.0f, t) +
                          ((100.0f - size) / 2.0f),
                      Lerp(anim.start.y * 100.0f, anim.end.y * 100.0f, t) +
                          ((100.0f - size) / 2.0f),
                      size, size},
                     {0, 0}, 0.0f, WHITE);
      anim.frame++;
      if (anim.frame == 100) {
        animating = false;
        board[anim.end.y][anim.end.x] = anim.piece;
      }
    };

    EndDrawing();

    if (animating)
      continue;

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      BoardCoordinates square = getMousedOverSquare();

      if (selection.x != -1) {
        // board[square.y][square.x] = board[selection.y][selection.x]; after
        // anim
        anim = PieceMovementAnimation(selection, square, 0,
                                      board[selection.y][selection.x]);
        animating = true;
        board[selection.y][selection.x] = 0;
        selection.x = -1;
      } else {
        selection = square;
      }
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      selection.x = -1;
    }
  }

  CloseWindow();
  return 0;
}
