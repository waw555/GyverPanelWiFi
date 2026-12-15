
// **************** НАСТРОЙКИ ТЕТРИС ****************
#define FAST_SPEED 20     // скорость падения при удержании "вниз" (меньше - быстрее)
#define STEER_SPEED 40    // скорость перемещения в бок при удержании кнопки (меньше - быстрее)
#define FULL_SCREEN 1     // 0 - ширина стакана равна его высоте; 1 - тетрис на всю ширину экрана

// --------------------- ДЛЯ РАЗРАБОТЧИКОВ ----------------------
#define ADD_COLOR 0x010101

int8_t fig = 0, ang = 0, pos = pWIDTH / 2, height = pHEIGHT - 1;
int8_t prev_ang, prev_pos, prev_height;

uint32_t colors[6] {0x0000EE, 0xEE0000, 0x00EE00, 0x00EEEE, 0xEE00EE, 0xEEEE00};
uint32_t color = 0x000088;
uint8_t  color_index;
uint8_t  linesToClear;
bool     down_flag = true;
uint8_t  lineCleanCounter;
uint8_t  left_offset, right_offset;

// самая важная часть программы! Координаты пикселей фигур
//  0 - палка
//  1 - кубик
//  2 - Г
//  3 - Г обратная
//  4 - Z
//  5 - Z обратная
//  6 - Т

const int8_t figures[7][12][2] PROGMEM = {
  {
    { -1, 0}, {1, 0}, {2, 0},
    {0, 1}, {0, 2}, {0, 3},
    { -1, 0}, {1, 0}, {2, 0},
    {0, 1}, {0, 2}, {0, 3},
  },
  {
    {0, 1}, {1, 0}, {1, 1},
    {0, 1}, {1, 0}, {1, 1},
    {0, 1}, {1, 0}, {1, 1},
    {0, 1}, {1, 0}, {1, 1},
  },
  {
    { -1, 0}, { -1, 1}, {1, 0},
    {0, 1}, {0, 2}, {1, 2},
    { -2, 1}, { -1, 1}, {0, 1},
    { -1, 0}, {0, 1}, {0, 2},
  },
  {
    { -1, 0}, {1, 0}, {1, 1},
    {0, 1}, {0, 2}, {1, 0},
    {0, 1}, {1, 1}, {2, 1},
    {0, 1}, {0, 2}, { -1, 2},
  },
  {
    { -1, 0}, {0, 1}, {1, 1},
    {0, 1}, { -1, 1}, { -1, 2},
    { -1, 0}, {0, 1}, {1, 1},
    {0, 1}, { -1, 1}, { -1, 2},
  },
  {
    { -1, 1}, {0, 1}, {1, 0},
    {0, 1}, {1, 1}, {1, 2},
    { -1, 1}, {0, 1}, {1, 0},
    {0, 1}, {1, 1}, {1, 2},
  },
  {
    { -1, 0}, {0, 1}, {1, 0},
    {0, 1}, {0, 2}, {1, 1},
    { -1, 1}, {0, 1}, {1, 1},
    { -1, 1}, {0, 1}, {0, 2},
  }
};

enum class TetrisPhase : uint8_t { Playing, Floor, Walls, Highlight, Fade, GameOver };
static TetrisPhase tetrisPhase = TetrisPhase::Playing;
static uint32_t tetrisFrameAt;
static uint8_t tetrisFrame, tetrisFirstLine;

// 29/29 «Тетрис» (MC_TETRIS).
// Падающие фигуры нужно поворачивать и укладывать в заполненные линии.
// Скорость задаёт игровой таймер падения; направления и ОК используются для игры.
void tetrisRoutine() {
  if (loadingFlag || gameOverFlag) {
    FastLED.clear();
    loadingFlag = false;
    gameOverFlag = false;
    tetrisPhase = TetrisPhase::Playing;

    if (FULL_SCREEN == 1) {
      left_offset = 0;
      right_offset = pWIDTH;
      newGameTetris();
    } else {
      left_offset = pWIDTH > pHEIGHT ? (pWIDTH - pHEIGHT) / 2 : 0;
      right_offset = pWIDTH > pHEIGHT ? pWIDTH - left_offset - (pWIDTH % 2 == 0 ? 1 : 0) : pWIDTH - 1;
      tetrisPhase = TetrisPhase::Floor;
      tetrisFrameAt = millis() - 25;
      tetrisFrame = 0;
      effectTimer.setInterval(6);
    }
  }

  if (tetrisPhase != TetrisPhase::Playing) {
    advanceTetrisAnimation();
    return;
  }

  bool timerReady = gameTimer.isReady();

  if (gameDemo && timerReady) checkTetrisButtons();

  if (buttons == 3) {        // кнопка нажата
    buttons = 4;
    stepLeft();
  }

  if (buttons == 1) {
    buttons = 4;
    stepRight();
  }

  if (buttons == 0 || buttons == 5) {
    buttons = 4;
    if (checkArea(3)) {       // проверка возможности поворота
      prev_ang = ang;         // запоминаем старый угол
      ang++;
      ang = ang % 4;          // изменяем ang от 0 до 3
      redrawFigure(prev_ang, pos, height);    // перерисовать фигуру
    }
  }

  if (buttons == 2) {         // кнопка вниз - "сбросить" фигуру
    buttons = 4;    
    gameTimer.setInterval(FAST_SPEED);  // увеличить скорость
  }

  if (!gamePaused && timerReady) {      // главный таймер игры
    prev_height = height;
  
    if (!checkArea(0)) {            // проверяем столкновение с другими фигурами
      if (height >= pHEIGHT - 2) {   // проиграл по высоте
        gameOverTetris();           // игра окончена, очистить всё
      } else {                      // если не достигли верха
        fixFigure();                // зафиксировать
        if (!beginTetrisLineClear()) newGameTetris();
      }
    } else if (height == 0) {       // если достигли дна
      fixFigure();                  // зафиксировать
      if (!beginTetrisLineClear()) newGameTetris();
    } else {                                // если путь свободен
      height--;                             // идём вниз
      redrawFigure(ang, pos, prev_height);  // перерисовка
    }
  }
}

// Заглушка чтения кнопок управления игрой
void checkTetrisButtons() {
  uint8_t value = random(7);
  switch (value) {
    case 1: 
      buttons = 1; 
      break;
    case 5: 
      buttons = 3; 
      break;
    case 0: 
    case 7: 
      buttons = 0; 
      break;
  }
}

// Find the next contiguous group of filled rows and animate it.
bool beginTetrisLineClear() {
  const int left = left_offset + 1;
  const int right = right_offset - 1;
  if (left > right) return false;

  linesToClear = 0;
  for (uint8_t y = 1; y < pHEIGHT; ++y) {
    bool full = true;
    for (int x = left; x <= right; ++x) {
      if (!getPixColorXY(x, y)) {
        full = false;
        break;
      }
    }
    if (!full) {
      if (linesToClear) break;
      continue;
    }
    if (!linesToClear) tetrisFirstLine = y;
    ++linesToClear;
  }
  if (!linesToClear) return false;

  lineCleanCounter += linesToClear;
  tetrisPhase = TetrisPhase::Highlight;
  tetrisFrame = left;
  tetrisFrameAt = millis() - 6;
  effectTimer.setInterval(6);
  return true;
}

void advanceTetrisAnimation() {
  const uint32_t now = millis();
  const uint32_t elapsed = now - tetrisFrameAt;
  switch (tetrisPhase) {
    case TetrisPhase::Floor: {
      if (elapsed < 25) return;
      tetrisFrameAt = now;
      const int left = int(pWIDTH / 2) - tetrisFrame;
      const int right = int(pWIDTH / 2) + tetrisFrame;
      if (left >= left_offset) drawPixelXY(left, 0, CRGB(0x1E1E1E));
      if (right <= right_offset) drawPixelXY(right, 0, CRGB(0x1E1E1E));
      if (left <= left_offset && right >= right_offset) {
        tetrisPhase = TetrisPhase::Walls;
        tetrisFrame = 0;
      } else {
        ++tetrisFrame;
      }
      return;
    }
    case TetrisPhase::Walls:
      if (elapsed < 25) return;
      tetrisFrameAt = now;
      drawPixelXY(left_offset, tetrisFrame, CRGB(0x1E1E1E));
      drawPixelXY(right_offset, tetrisFrame, CRGB(0x1E1E1E));
      if (++tetrisFrame == pHEIGHT) newGameTetris();
      return;
    case TetrisPhase::Highlight:
      if (elapsed < 6) return;
      tetrisFrameAt = now;
      for (uint8_t i = 0; i < linesToClear; ++i) {
        drawPixelXY(tetrisFrame, tetrisFirstLine + i, CRGB::White);
      }
      if (++tetrisFrame == right_offset) tetrisPhase = TetrisPhase::Fade;
      return;
    case TetrisPhase::Fade: {
      if (elapsed < 10) return;
      const uint32_t step = (elapsed - 10) / 5;
      for (int x = left_offset + 1; x < right_offset; ++x) {
        if (step <= 30) {
          const uint8_t shade = 240 - 8 * step;
          for (uint8_t i = 0; i < linesToClear; ++i) {
            drawPixelXY(x, tetrisFirstLine + i, CRGB(shade, shade, shade));
          }
        } else {
          for (uint8_t y = tetrisFirstLine; y < pHEIGHT; ++y) {
            const int source = y + linesToClear;
            drawPixelXY(x, y, source < pHEIGHT ? getPixColorXY(x, source) : 0);
          }
        }
      }
      if (step > 30 && !beginTetrisLineClear()) newGameTetris();
      return;
    }
    case TetrisPhase::GameOver:
      if (elapsed >= 270) gameOverFlag = true;
      return;
    case TetrisPhase::Playing:
      return;
  }
}

// функция фиксации фигуры
void fixFigure() {
  color += ADD_COLOR;                   // чутка перекрасить
  redrawFigure(ang, pos, prev_height);  // перерисовать
}

// проигрыш
void gameOverTetris() {
  FastLED.clear();
  lineCleanCounter = 0;
  gamePaused = !gameDemo;
  tetrisFrameAt = millis();
  tetrisPhase = TetrisPhase::GameOver;
}

// новый раунд
void newGameTetris() {
  tetrisPhase = TetrisPhase::Playing;
  gameOverFlag = false;

  setTimersForMode(MC_TETRIS);   // восстановить скорость

  buttons = 4;
  height = pHEIGHT;    // высота = высоте матрицы
  pos = pWIDTH / 2;    // фигура появляется в середине
  fig = random(7);     // выбираем случайно фигуру
  ang = random(4);     // и угол поворота
  //color = colors[random(6)];      // случайный цвет

  color_index++;
  color_index = color_index % 6;    // все цвета по очереди
  color = colors[color_index];

  // если включен демо-режим, позицию по горизонтали выбираем случайно
  if (gameDemo) {
    if (FULL_SCREEN == 1) {
      pos = random(left_offset, right_offset);
    } else{
      pos = random(left_offset+2, right_offset - 1);
    }
  }
      
  down_flag = false;  // разрешаем ускорять кнопкой "вниз"
}

// управление фигурами вправо и влево
void stepRight() {
  uint8_t x_en = right_offset - 1;
  if (checkArea(1)) {
    prev_pos = pos;
    if (++pos >= x_en) pos = x_en;
    redrawFigure(ang, prev_pos, height);
  }
}

void stepLeft() {
  if (checkArea(2)) {
    prev_pos = pos;
    if (--pos < left_offset + 1) pos = left_offset + 1;
    redrawFigure(ang, prev_pos, height);
  }
}

// проверка на столкновения
bool checkArea(int8_t check_type) {
  // check type:
  // 0 - проверка лежащих фигур и пола
  // 1 - проверка стенки справа и фигур
  // 2 - проверка стенки слева и фигур
  // 3 - проверка обеих стенок и пола

  bool   flag = true;
  int8_t X, Y;
  bool   offset = 1;
  int8_t this_ang = ang;

  // этот режим для проверки поворота. Поэтому "поворачиваем"
  // фигуру на следующий угол чтобы посмотреть, не столкнётся ли она с чем
  if (check_type == 3) {
    this_ang++;
    this_ang = this_ang % 4;
    offset = 0;   // разрешаем оказаться вплотную к стенке
  }

  uint8_t x_st = left_offset + 1;
  uint8_t x_en = right_offset - 1;

  for (uint8_t i = 0; i < 4; i++) {
    // проверяем точки фигуры
    // pos, height - координаты главной точки фигуры в ГЛОБАЛЬНОЙ системе координат
    // X, Y - координаты остальных трёх точек в ГЛОБАЛЬНОЙ системе координат
    if (i == 0) {   // стартовая точка фигуры (начало отсчёта)
      X = pos;
      Y = height;
    } else {        // остальные три точки
      // получаем глобальные координаты точек, прибавив их положение в
      // системе координат главной точки к координатам самой главной
      // точки в глобальной системе координат. Если ты до сюда дочитал,
      // то стукни мне на почту alex@alexgyver.ru . Печенек не дам, но ты молодец!
      X = pos + (int8_t)pgm_read_byte(&figures[fig][this_ang * 3 + i - 1][0]);
      Y = height + (int8_t)pgm_read_byte(&figures[fig][this_ang * 3 + i - 1][1]);

      // дичь дикая! Но на самом деле просто восстанавливаем из прогмема данные
      // и берём нужное число в массиве. Откуда все эти * 3 -1 ... можно додуматься
    }

    // границы поля
    if (check_type == 1 || check_type == 3) {
      if (X + 1 > x_en) flag = false;    // смотрим следующий справа
      uint32_t getColor = 0;
      if (Y < pHEIGHT)
        getColor = getPixColorXY(X + offset, Y);
      if ((getColor != color) && (getColor != 0x000000)) {
        flag = false;         // если не СВОЙ цвет и не чёрный
      }
    }
    
    if (check_type == 2 || check_type == 3) {
      if (X - 1 < x_st) flag = false;    // смотрим следующий слева
      uint32_t getColor = 0;
      if (Y < pHEIGHT)
        getColor = getPixColorXY(X - offset, Y);
      if ((getColor != color) && (getColor != 0x000000)) {
        flag = false;         // если не СВОЙ цвет и не чёрный
      }
    }

    if (check_type == 0 || check_type == 3) {
      uint32_t getColor = 0;
      if (Y < pHEIGHT) {
        getColor = getPixColorXY(X, Y - 1);
        if ((getColor != color) && (getColor != 0x000000)) {
          flag = false;         // если не СВОЙ цвет и не чёрный
        }
      }
    }
  }
  return flag;    // возвращаем глобальный флаг, который говорит о том, столкнёмся мы с чем то или нет
}

// функция, которая удаляет текущую фигуру (красит её чёрным)
// а затем перерисовывает её в новом положении
void redrawFigure(int8_t clr_ang, int8_t clr_pos, int8_t clr_height) {
  drawFigure(fig, clr_ang, clr_pos, clr_height, 0x000000);            // стереть фигуру
  drawFigure(fig, ang, pos, height, color);                           // отрисовать
}

// функция, отрисовывающая фигуру заданным цветом и под нужным углом
void drawFigure(uint8_t figure, uint8_t angle, uint8_t x, uint8_t y, uint32_t color) {
  drawPixelXY(x, y, color);         // рисуем точку начала координат фигуры
  int8_t X, Y;                      // вспомогательные
  for (uint8_t i = 0; i < 3; i++) {    // рисуем 4 точки фигуры
    // что происходит: рисуем фигуру относительно текущей координаты падающей точки
    // просто прибавляем "смещение" из массива координат фигур
    // для этого идём в прогмем (функция pgm_read_byte)
    // обращаемся к массиву по адресу &figures
    // преобразовываем число в int8_t (так как progmem работает только с "unsigned"
    // angle * 3 + i - обращаемся к координатам согласно текущему углу поворота фигуры

    X = x + (int8_t)pgm_read_byte(&figures[figure][angle * 3 + i][0]);
    Y = y + (int8_t)pgm_read_byte(&figures[figure][angle * 3 + i][1]);
    if (Y > pHEIGHT - 1) continue;   // если выходим за пределы поля, пропустить отрисовку
    drawPixelXY(X, Y, color);
  }
}
