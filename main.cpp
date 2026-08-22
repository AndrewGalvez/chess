#include <cstring>
#include <iostream>
#include <raylib.h>
#include <raymath.h>
#include <unordered_map>
#include <vector>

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

bool isPathClear(int board[8][8], BoardCoordinates start,
                 BoardCoordinates end) {
  int dx = end.x - start.x;
  int dy = end.y - start.y;

  int stepX = (dx > 0) - (dx < 0);
  int stepY = (dy > 0) - (dy < 0);

  int x = start.x + stepX;
  int y = start.y + stepY;

  while (x != end.x || y != end.y) {
    if (board[y][x] != 0)
      return false;
    x += stepX;
    y += stepY;
  }

  return true;
}

bool moveAllowed(int board[8][8], BoardCoordinates start,
                 BoardCoordinates end) {
  int piece_type = std::abs(board[start.y][start.x]);
  bool piece_side = board[start.y][start.x] > 0;
  int end_v = board[end.y][end.x];

  if (start.x > 7 || start.x < 0 || start.y > 7 || start.y < 0)
    return false;
  if (end.x > 7 || end.x < 0 || end.y > 7 || end.y < 0)
    return false;

  if (board[end.y][end.x] != 0 && (board[end.y][end.x] > 0) == piece_side)
    return false;

  // rook
  if (piece_type == 4) {
    if (start.x == end.x xor start.y == end.y)
      return isPathClear(board, start, end);
  }
  // king
  if (piece_type == 6) {
    if (std::abs(start.x - end.x) < 2 && std::abs(start.y - end.y) < 2)
      return true;
  }
  // pawn
  if (piece_type == 1) {
    // move forward
    if (piece_side) { // white
      if (start.y - end.y == 1 && start.x == end.x && end_v == 0)
        return true;
      if (start.y - end.y == 2 && start.x == end.x && start.y == 6 &&
          end_v == 0)
        return true;
      if (start.y - end.y == 1 && std::abs(start.x - end.x) == 1 && end_v != 0)
        return true;
    } else {
      if (start.y - end.y == -1 && start.x == end.x && end_v == 0) // black
        return true;
      if (start.y - end.y == -2 && start.x == end.x && start.y == 1 &&
          end_v == 0)
        return true;
      if (start.y - end.y == -1 && std::abs(start.x - end.x) == 1 && end_v != 0)
        return true;
    }
  }
  // bishop
  if (piece_type == 3) {
    int dist_x = std::abs(start.x - end.x);
    int dist_y = std::abs(start.y - end.y);

    if (dist_x == dist_y)
      return isPathClear(board, start, end);
  }
  // queen
  if (piece_type == 5) {
    int dist_x = std::abs(start.x - end.x);
    int dist_y = std::abs(start.y - end.y);
    if ((dist_x == dist_y) || ((start.x == end.x) || (start.y == end.y)))
      return isPathClear(board, start, end);
  }
  // knight
  if (piece_type == 2) {
    int dist_x = std::abs(start.x - end.x);
    int dist_y = std::abs(start.y - end.y);
    if ((dist_x == 2 && dist_y == 1) xor (dist_x == 1 && dist_y == 2)) {
      return true;
    }
  }

  return false;
};

bool isSideInCheck(int board[8][8], bool white) {
  BoardCoordinates king(-1, -1);
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      if (board[j][i] == (white ? 6 : -6)) {
        king = BoardCoordinates(j, i);
        break;
      }
    }
  }

  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      int piece = board[j][i];
      if (piece == 0)
        continue;
      bool piece_is_white = piece > 0;
      if (piece_is_white == white)
        continue;
      if (moveAllowed(board, BoardCoordinates(j, i), king))
        return true;
    }
  }
  return false;
};

bool isMoveLegal(int board[8][8], BoardCoordinates start, BoardCoordinates end,
                 bool white) {
  if (moveAllowed(board, start, end)) {
    // simulate move to look for check
    int tmp[8][8];
    memcpy(tmp, board, sizeof(tmp));
    tmp[end.y][end.x] = tmp[start.y][start.x];
    tmp[start.y][start.x] = 0;

    return !isSideInCheck(tmp, white);
  }

  return false;
};

bool hasLegalMove(int board[8][8], bool white) {
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      int piece = board[j][i];
      if (piece == 0 || (piece > 0) != white)
        continue;
      for (int k = 0; k < 8; k++) {
        for (int l = 0; l < 8; l++) {
          if (i == k && j == l)
            continue;
          if (isMoveLegal(board, BoardCoordinates(j, i), BoardCoordinates(l, k),
                          white))
            return true;
        }
      }
    }
  }
  return false;
}

bool isCheckMate(int board[8][8], bool white) {
  return isSideInCheck(board, white) && !hasLegalMove(board, white);
};

bool isStaleMate(int board[8][8], bool white) {
  return !isSideInCheck(board, white) && !hasLegalMove(board, white);
}

int main() {
  InitWindow(1000, 800, "chess");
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

  bool white_winner = true;
  bool game_draw = false;
  bool game_over = false;

  BoardCoordinates selection(6, -1);

  PieceMovementAnimation anim({0, 0}, {0, 0}, 50, 0);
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
        if (board[col][row] == 6 && isSideInCheck(board, true)) {
          DrawRectangle(row * 100, col * 100, 100, 100, ColorAlpha(RED, 0.3));
        }
        if (board[col][row] == -6 && isSideInCheck(board, false)) {
          DrawRectangle(row * 100, col * 100, 100, 100, ColorAlpha(RED, 0.3));
        }
      }
    }

    if (animating) {
      float t = easeInOut(anim.frame / 50.0f);
      float scale_t = trapezoidEase(t);
      float size = 90 + (10 * scale_t);

      DrawTexturePro(piece_textures[anim.piece], {0, 0, 42, 42},
                     {Lerp(anim.start.x * 100.0f, anim.end.x * 100.0f, t) +
                          ((100.0f - size) / 2.0f),
                      Lerp(anim.start.y * 100.0f, anim.end.y * 100.0f, t) +
                          ((100.0f - size) / 2.0f),
                      size, size},
                     {0, 0}, 0.0f, WHITE);
      anim.frame += 10; // temp, should be 1
      if (anim.frame == 50 || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        animating = false;
        board[anim.end.y][anim.end.x] = anim.piece;
        if (std::abs(board[anim.end.y][anim.end.x]) == 1) // promotion
        {
          int piece = board[anim.end.y][anim.end.x];
          if (piece > 0) {
            if (anim.end.y == 0)
              board[anim.end.y][anim.end.x] = 5;
          } else if (anim.end.y == 7) {
            board[anim.end.y][anim.end.x] = -5;
          }
        }
        if (isCheckMate(board, true)) {
          white_winner = false;
          game_over = true;
          game_draw = false;
          for (auto &x : board)
            for (int y : x)
              std::cout << y << "\n";
        }
        if (isCheckMate(board, false)) {
          white_winner = true;
          game_over = true;
          game_draw = false;
          for (auto &x : board)
            for (auto y : x)
              std::cout << y << " ";
        }
        if (isStaleMate(board, true) || isStaleMate(board, false)) {
          white_winner = false;
          game_over = true;
          game_draw = true;
          for (auto &x : board)
            for (auto y : x)
              std::cout << y << " ";
        }

        anim.frame = 50;
      }
    };

    DrawRectangle(800, 0, 10, 800, BLACK);
    DrawRectangle(810, 0, 190, 800, BROWN);
    DrawText(turn == TURN_WHITE ? "White to move" : "Black to move", 815, 10,
             22, WHITE);
    DrawRectangle(825, 50, 150, 50,
                  turn != TURN_BLACK
                      ? ColorLerp(BLACK, WHITE, anim.frame / 50.0f)
                      : ColorLerp(WHITE, BLACK, anim.frame / 50.0f));

    if (game_over) {
      const char *game_result_text;
      if (game_draw)
        game_result_text = "Draw";
      else {
        if (white_winner)
          game_result_text = "White Wins";
        else
          game_result_text = "Black Wins";
      }

      DrawText(game_result_text, 815, 200, 32, GREEN);
      DrawRectangleRounded({205, 305, 390, 190}, 0.2f, 26,
                           ColorAlpha(BLACK, 0.5));
      DrawText(game_result_text, 400 - MeasureText(game_result_text, 50) / 2,
               375, 50, GREEN);
    }

    EndDrawing();

    if (game_over)
      continue;

    if (animating)
      continue;

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      BoardCoordinates square = getMousedOverSquare();

      bool is_selection_turn = false;
      if (turn == TURN_WHITE && board[selection.y][selection.x] > 0)
        is_selection_turn = true;
      if (turn == TURN_BLACK && board[selection.y][selection.x] < 0)
        is_selection_turn = true;

      if (selection.x != -1 && is_selection_turn &&
          isMoveLegal(board, selection, square, turn == TURN_WHITE)) {
        // board[square.y][square.x] = board[selection.y][selection.x]; after
        // anim
        anim = PieceMovementAnimation(selection, square, 0,
                                      board[selection.y][selection.x]);
        animating = true;
        board[selection.y][selection.x] = 0;
        selection.x = -1;
        // swap turn
        turn = turn == TURN_BLACK ? TURN_WHITE : TURN_BLACK;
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
