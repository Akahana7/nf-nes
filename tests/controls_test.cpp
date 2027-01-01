// SPDX-License-Identifier: MPL-2.0
/* すべての入力の NES 対応表を確かめるテスト。パッドは機種ごとに位置で、
 * iDrive コントローラー、デスクトップのキーボード、車両信号
 * （README の Controls の節）。ゲームやコアは動かさず、対応表
 * （PadMapper）に直接入力を入れて、押されるボタンだけを確かめる。 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "controls.hpp"
#include "libretro.h"
#include "nbt/app/video.hpp"
#include "nbt/frontend/hints.hpp"

using nbt::frontend::PadMapper;

namespace {

/* 失敗したらファイル名と行番号を出して即終了する。 */
#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      exit(1);                                                        \
    }                                                                 \
  } while (0)

/* 16 個のジョイパッドボタンのうち action だけが押されていれば真。
 * action が -1 なら、どれも押されていないときに真。 */
bool only(const PadMapper& m, int action) {
  for (int id = 0; id < 16; ++id) {
    if (m.held(id) != (id == action)) return false;
  }
  return true;
}

/* 接続済みのゲームパッドのワイヤ状態を作る。ボタンと機種だけを指定する。 */
nbt_gamepad_wire_state pad(uint32_t buttons, unsigned family) {
  nbt_gamepad_wire_state s;
  memset(&s, 0, sizeof(s));
  s.connected = 1;
  s.family = static_cast<uint8_t>(family);
  s.buttons = buttons;
  return s;
}

struct Expect {
  uint32_t control;
  int action;
};

void test_pads() {
  /* 押すボタンと、期待するファミコンのボタン。-1 は「何も押されないはず」
   * のもの。ファミコンのパッドにないショルダー（LB・RB）と、スティックの
   * 押し込み（LS・RS）がそれにあたる。 */
  const Expect buttons[] = {{NBT_GAMEPAD_SOUTH, RETRO_DEVICE_ID_JOYPAD_B},
                            {NBT_GAMEPAD_EAST, RETRO_DEVICE_ID_JOYPAD_A},
                            {NBT_GAMEPAD_WEST, RETRO_DEVICE_ID_JOYPAD_B},
                            {NBT_GAMEPAD_NORTH, RETRO_DEVICE_ID_JOYPAD_A},
                            {NBT_GAMEPAD_LB, -1},
                            {NBT_GAMEPAD_RB, -1},
                            {NBT_GAMEPAD_VIEW, RETRO_DEVICE_ID_JOYPAD_SELECT},
                            {NBT_GAMEPAD_MENU, RETRO_DEVICE_ID_JOYPAD_START},
                            {NBT_GAMEPAD_UP, RETRO_DEVICE_ID_JOYPAD_UP},
                            {NBT_GAMEPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_DOWN},
                            {NBT_GAMEPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_LEFT},
                            {NBT_GAMEPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_RIGHT},
                            {NBT_GAMEPAD_LS, -1},
                            {NBT_GAMEPAD_RS, -1}};
  /* 機種（ファミリー）ごとに全ボタンを試す。押して確認し、離して確認する。 */
  for (unsigned family = 0; family <= NBT_GAMEPAD_FAMILY_MAX; ++family) {
    PadMapper* m = new PadMapper(nes::controls());
    uint64_t now = 0;
    for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); ++i) {
      m->gamepad(pad(buttons[i].control, family), ++now);
      CHECK(only(*m, buttons[i].action));
      m->gamepad(pad(0, family), ++now);
      CHECK(only(*m, -1));
    }
    /* 左スティックは十字キー（左に倒すと LEFT）。トリガーを大きく踏んでも
     * 何も起きない。ファミコンのパッドにショルダーはない。 */
    nbt_gamepad_wire_state s = pad(0, family);
    s.lx = -20000;
    m->gamepad(s, ++now);
    CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_LEFT));
    s.lx = 0;
    s.lt = 40000;
    m->gamepad(s, ++now);
    CHECK(only(*m, -1));
    s.lt = 0;
    s.rt = 40000;
    m->gamepad(s, ++now);
    CHECK(only(*m, -1));
    /* メニューを開くのは View と Menu の同時押し、または Xbox・PS ボタン
     * 単独。どちらも poll が kCommandMenu を返す。 */
    m->gamepad(pad(0, family), ++now);
    m->gamepad(pad(NBT_GAMEPAD_VIEW | NBT_GAMEPAD_MENU, family), ++now);
    CHECK(m->poll(now) == nbt::frontend::kCommandMenu);
    m->gamepad(pad(0, family), ++now);
    m->gamepad(pad(NBT_GAMEPAD_GUIDE, family), ++now);
    CHECK(m->poll(now) == nbt::frontend::kCommandMenu);
    delete m;
  }
  /* メニューに表示するボタン名はパッドの機種に従う。Xbox では下のボタンが
   * 「A」、DualSense では「Cross」。 */
  CHECK(!strcmp(nbt::frontend::pad_button_name(NBT_GAMEPAD_FAMILY_XBOX, NBT_GAMEPAD_SOUTH), "A"));
  CHECK(!strcmp(nbt::frontend::pad_button_name(NBT_GAMEPAD_FAMILY_DUALSENSE, NBT_GAMEPAD_SOUTH),
                "Cross"));
}

void test_controller() {
  PadMapper* m = new PadMapper(nes::controls());
  nbt_controller_wire_state c;
  memset(&c, 0, sizeof(c));
  c.connected = 1;
  /* 押すキーと、期待するファミコンのボタン。 */
  const Expect keys[] = {{NBT_CONTROLLER_PUSH, RETRO_DEVICE_ID_JOYPAD_A},
                         {NBT_CONTROLLER_TILT_UP, RETRO_DEVICE_ID_JOYPAD_UP},
                         {NBT_CONTROLLER_TILT_DOWN, RETRO_DEVICE_ID_JOYPAD_DOWN},
                         {NBT_CONTROLLER_TILT_LEFT, RETRO_DEVICE_ID_JOYPAD_LEFT},
                         {NBT_CONTROLLER_TILT_RIGHT, RETRO_DEVICE_ID_JOYPAD_RIGHT},
                         {NBT_CONTROLLER_MEDIA, RETRO_DEVICE_ID_JOYPAD_SELECT},
                         {NBT_CONTROLLER_OPTION, RETRO_DEVICE_ID_JOYPAD_START},
                         {NBT_CONTROLLER_FAVOURITE(0), RETRO_DEVICE_ID_JOYPAD_B},
                         {NBT_CONTROLLER_FAVOURITE(1), RETRO_DEVICE_ID_JOYPAD_A},
                         {NBT_CONTROLLER_FAVOURITE(2), RETRO_DEVICE_ID_JOYPAD_SELECT},
                         {NBT_CONTROLLER_FAVOURITE(3), RETRO_DEVICE_ID_JOYPAD_START}};
  uint64_t now = 0;
  /* キーを押して確認し、離して確認する。 */
  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
    c.keys = keys[i].control;
    const nbt::controller::Event down = {keys[i].control, 0, 0};
    m->controller(c, down, ++now);
    CHECK(only(*m, keys[i].action));
    c.keys = 0;
    const nbt::controller::Event up = {0, keys[i].control, 0};
    m->controller(c, up, ++now);
    CHECK(only(*m, -1));
  }
  /* ノブを回してもゲーム中は何も起きない（メニューでは項目が動く）。
   * 回した直後も、ノブの保持時間 150ms を過ぎたあとも同じ。 */
  const nbt::controller::Event left = {0, 0, -1};
  m->controller(c, left, 100);
  CHECK(only(*m, -1));
  m->poll(260);
  CHECK(only(*m, -1));
  /* BACK のタップは B。1000 に押して 1100 に離す（100ms の短い押し）が
   * B になる。MENU は押すとメニューを開く。 */
  const nbt::controller::Event none = {0, 0, 0};
  c.keys = NBT_CONTROLLER_BACK;
  m->controller(c, none, 1000);
  c.keys = 0;
  m->controller(c, none, 1100);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_B));
  const nbt::controller::Event menu = {NBT_CONTROLLER_MENU, 0, 0};
  c.keys = NBT_CONTROLLER_MENU;
  m->controller(c, menu, 2000);
  CHECK(m->poll(2000) == nbt::frontend::kCommandMenu);
  delete m;
}

void test_keyboard() {
  PadMapper* m = new PadMapper(nes::controls());
  /* デスクトップのキー対応。z が B、x が A、a が B（連射位置）、
   * s が A（連射位置）、
   * Return がスタート、右 Shift がセレクト。矢印キーは左（LEFT）だけが
   * この表にある。 */
  const Expect keys[] = {{'z', RETRO_DEVICE_ID_JOYPAD_B},
                         {'x', RETRO_DEVICE_ID_JOYPAD_A},
                         {'a', RETRO_DEVICE_ID_JOYPAD_B},
                         {'s', RETRO_DEVICE_ID_JOYPAD_A},
                         {nbt::app::kHostKeyReturn, RETRO_DEVICE_ID_JOYPAD_START},
                         {nbt::app::kHostKeyRightShift, RETRO_DEVICE_ID_JOYPAD_SELECT},
                         {nbt::app::kHostKeyLeft, RETRO_DEVICE_ID_JOYPAD_LEFT}};
  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
    m->host_key(static_cast<int>(keys[i].control), true);
    CHECK(only(*m, keys[i].action));
    m->host_key(static_cast<int>(keys[i].control), false);
    CHECK(only(*m, -1));
  }
  /* Escape はメニューを開く。 */
  m->host_key(nbt::app::kHostKeyEscape, true);
  CHECK(m->poll(0) == nbt::frontend::kCommandMenu);
  delete m;
}

/* テスト用の CarData ファイルを1つ書く。ブリッジが車両信号を渡すのと
 * 同じ形式（nbt-bridge1-cds-<名前>）で、先頭の数字はシーケンス番号、
 * その後に JSON の値を書く。テストではシーケンスは 1 固定。 */
void car_write(const char* dir, const char* name, const char* value) {
  char path[512];
  snprintf(path, sizeof(path), "%s/nbt-bridge1-cds-%s", dir, name);
  FILE* f = fopen(path, "wb");
  CHECK(f != NULL);
  fprintf(f, "1 %s\n", value);
  fclose(f);
}

/* 車両信号をゲームの入力にするしくみ（src/controls.cpp）。ハンドル・
 * ペダル・シフトが、車が止まっているときだけ効く。ゲートは速度だけ
 * で、ギアは関係ない。だからシフトは、P でなくても止まっていれば
 * 効く。テストは本物の CarData ではなく、NBT_CDS_DIR に置いた
 * ファイルで車両信号をまねる。 */
void test_car_data() {
  char dir[] = "/tmp/nbt-nes-car-XXXXXX";
  CHECK(mkdtemp(dir) != NULL);
  /* 車両信号の初期状態。ギアは 3、速度は 0、ハンドルはまっすぐ、
   * アクセル 0、ブレーキは未踏の 16（実測値。真偽値ではない）、
   * 方向指示は 0（中立）。NBT_CDS_DIR をこの一時フォルダに向ける。 */
  car_write(dir, "driving.gear", "{\"gear\":3}");
  car_write(dir, "driving.speedActual", "{\"speedActual\":0}");
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":0.0}}");
  car_write(dir, "driving.acceleratorPedal", "{\"acceleratorPedal\":{\"position\":0}}");
  car_write(dir, "driving.brakeContact", "{\"brakeContact\":16}");
  car_write(dir, "controls.turnSignal", "{\"turnSignal\":0}");
  setenv("NBT_CDS_DIR", dir, 1);
  PadMapper* m = new PadMapper(nes::controls());
  /* ハンドルが既定の 10°を超えると、その方向を押し続ける。符号は実測
   * どおり負が右、正が左：-45°で右、45°で左。 */
  m->poll(0);
  CHECK(only(*m, -1));
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":-45.0}}");
  m->poll(1);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_RIGHT));
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":45.0}}");
  m->poll(2);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_LEFT));
  /* ペダル。実測値で確かめる：アクセル position は全開で 26、既定の
   * しきい値 3 以上で A。ブレーキは踏むと 19〜23、しきい値 18 以上で
   * B。両方同時に押せる。アクセル 2・ブレーキ未踏 16 では何も押され
   * ない（当初のしきい値では B が常時ONだった）。 */
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":0.0}}");
  car_write(dir, "driving.acceleratorPedal", "{\"acceleratorPedal\":{\"position\":26}}");
  car_write(dir, "driving.brakeContact", "{\"brakeContact\":20}");
  m->poll(3);
  CHECK(m->held(RETRO_DEVICE_ID_JOYPAD_A) && m->held(RETRO_DEVICE_ID_JOYPAD_B) &&
        !m->held(RETRO_DEVICE_ID_JOYPAD_LEFT) && !m->held(RETRO_DEVICE_ID_JOYPAD_RIGHT));
  car_write(dir, "driving.acceleratorPedal", "{\"acceleratorPedal\":{\"position\":2}}");
  car_write(dir, "driving.brakeContact", "{\"brakeContact\":16}");
  m->poll(4);
  CHECK(only(*m, -1));
  /* 上下は方向指示レバー。左（1）の間は下、右（2）の間は上を押し
   * 続け（2026-12-28実車で両方向の反応と左=1を確認し、操作感覚で
   * 入れ替えた）、中立（0）に戻ると離れる。 */
  car_write(dir, "controls.turnSignal", "{\"turnSignal\":1}");
  m->poll(4);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_DOWN));
  car_write(dir, "controls.turnSignal", "{\"turnSignal\":2}");
  m->poll(4);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_UP));
  car_write(dir, "controls.turnSignal", "{\"turnSignal\":0}");
  m->poll(4);
  CHECK(only(*m, -1));
  /* 走り出すとゲートが閉じる。ハンドルを 45°に切っても右は押されない。
   * キーボード（x＝A）はそのまま遊べる。ゲートが閉じている間のギア
   * 変化（3→4）は、後で何も起こさない（古いエッジが残らない）。 */
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":-45.0}}");
  car_write(dir, "driving.speedActual", "{\"speedActual\":10}");
  m->poll(5);
  CHECK(!m->held(RETRO_DEVICE_ID_JOYPAD_RIGHT));
  m->host_key('x', true);
  CHECK(m->held(RETRO_DEVICE_ID_JOYPAD_A));
  m->host_key('x', false);
  car_write(dir, "driving.gear", "{\"gear\":4}");
  /* 再び止まると（速度 0）、ハンドルが効き始める。ギアは 4 のまま
   * （P ではない）でも効く。ゲートは速度だけだからだ。走行中に変えた
   * ギアは、止まっても何も起こさない。 */
  car_write(dir, "driving.speedActual", "{\"speedActual\":0}");
  m->poll(6);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_RIGHT));
  /* 上下はマニュアルモードのシフト操作。シフトダウン（ギアの値が
   * 4→3 に下がる）で上が 150ms だけ押され、シフトアップ（3→4）で
   * 下が 150ms だけ押される。ハンドルは右を押し続けているので、
   * パルス中は右と上下の両方が押された状態になる。パルスが切れると
   * （200ms 後・400ms 後）、右だけが残る。 */
  car_write(dir, "driving.gear", "{\"gear\":3}");
  m->poll(7);
  CHECK(m->held(RETRO_DEVICE_ID_JOYPAD_UP) && m->held(RETRO_DEVICE_ID_JOYPAD_RIGHT) &&
        !m->held(RETRO_DEVICE_ID_JOYPAD_DOWN));
  m->poll(200);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_RIGHT));
  car_write(dir, "driving.gear", "{\"gear\":4}");
  m->poll(201);
  CHECK(m->held(RETRO_DEVICE_ID_JOYPAD_DOWN) && m->held(RETRO_DEVICE_ID_JOYPAD_RIGHT) &&
        !m->held(RETRO_DEVICE_ID_JOYPAD_UP));
  m->poll(400);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_RIGHT));
  /* 設定 steer_angle でしきい値を変えられる。-15°（右）は既定の 10 では
   * 右が入り、30 にすると入らず、5 に戻すと入る。 */
  nbt::app::Settings settings;
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":-15.0}}");
  m->poll(401);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_RIGHT));
  CHECK(settings.set("steer_angle", "30"));
  m->apply_settings(settings);
  m->poll(402);
  CHECK(only(*m, -1));
  CHECK(settings.set("steer_angle", "5"));
  m->apply_settings(settings);
  m->poll(403);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_RIGHT));
  /* 設定 accel_threshold でアクセルのしきい値を変えられる。position 4
   * は既定の 3 では A が入り、8 にすると入らず、1 に戻すと入る。
   * ハンドルは中央に戻して A だけを見る。 */
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":0.0}}");
  car_write(dir, "driving.acceleratorPedal", "{\"acceleratorPedal\":{\"position\":4}}");
  m->poll(403);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_A));
  CHECK(settings.set("accel_threshold", "8"));
  m->apply_settings(settings);
  m->poll(403);
  CHECK(only(*m, -1));
  CHECK(settings.set("accel_threshold", "1"));
  m->apply_settings(settings);
  m->poll(403);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_A));
  car_write(dir, "driving.acceleratorPedal", "{\"acceleratorPedal\":{\"position\":0}}");
  /* 設定 input_mode の切り替え。pad では車両信号が止まりパッドが効き、
   * car ではパッドが止まり車両信号が効く。auto はパッド接続中は
   * パッド、抜くと車両信号に戻る。 */
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":-45.0}}");
  CHECK(settings.set("input_mode", "pad"));
  m->apply_settings(settings);
  m->poll(404);
  CHECK(only(*m, -1));
  m->gamepad(pad(NBT_GAMEPAD_SOUTH, NBT_GAMEPAD_FAMILY_XBOX), 405);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_B));
  CHECK(settings.set("input_mode", "car"));
  m->apply_settings(settings);
  CHECK(only(*m, -1));
  m->poll(406);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_RIGHT));
  CHECK(settings.set("input_mode", "auto"));
  m->apply_settings(settings);
  m->gamepad(pad(NBT_GAMEPAD_SOUTH, NBT_GAMEPAD_FAMILY_XBOX), 407);
  m->poll(407);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_B));
  nbt_gamepad_wire_state gone;
  memset(&gone, 0, sizeof(gone));
  m->gamepad(gone, 408);
  m->poll(408);
  CHECK(only(*m, RETRO_DEVICE_ID_JOYPAD_RIGHT));
  /* 連射。turbo_a=30 ではアクセル（A）を踏み続けても 33ms 周期で
   * 1フレームだけ ON になり、turbo_b=off のブレーキ（B）は保持の
   * まま。A・B 独立に効く。ハンドルは中央、input_mode は auto で
   * パッドなし（車両信号が効く状態）に戻す。 */
  car_write(dir, "driving.steeringWheel", "{\"steeringWheel\":{\"angle\":0.0}}");
  car_write(dir, "driving.acceleratorPedal", "{\"acceleratorPedal\":{\"position\":26}}");
  car_write(dir, "driving.brakeContact", "{\"brakeContact\":20}");
  CHECK(settings.set("turbo_a", "30"));
  CHECK(settings.set("turbo_b", "off"));
  m->apply_settings(settings);
  m->poll(1000);
  CHECK(m->held(RETRO_DEVICE_ID_JOYPAD_A) && m->held(RETRO_DEVICE_ID_JOYPAD_B));
  m->poll(1017);
  CHECK(!m->held(RETRO_DEVICE_ID_JOYPAD_A) && m->held(RETRO_DEVICE_ID_JOYPAD_B));
  m->poll(1033);
  CHECK(m->held(RETRO_DEVICE_ID_JOYPAD_A) && m->held(RETRO_DEVICE_ID_JOYPAD_B));
  /* D レンジ警告。ギア 4（D）で表示、N（1）・R（2）でも維持、
   * P（3）で消える。Input=pad でも、速度が出てゲートが閉じても
   * 警告自体は出る。 */
  car_write(dir, "driving.gear", "{\"gear\":3}");
  m->poll(1099);
  CHECK(!m->warning());
  car_write(dir, "driving.gear", "{\"gear\":4}");
  m->poll(1100);
  CHECK(m->warning() != NULL);
  CHECK(settings.set("input_mode", "pad"));
  m->apply_settings(settings);
  car_write(dir, "driving.speedActual", "{\"speedActual\":10}");
  car_write(dir, "driving.gear", "{\"gear\":1}");
  m->poll(1101);
  CHECK(m->warning() != NULL);
  car_write(dir, "driving.gear", "{\"gear\":2}");
  m->poll(1102);
  CHECK(m->warning() != NULL);
  car_write(dir, "driving.gear", "{\"gear\":3}");
  m->poll(1103);
  CHECK(!m->warning());
  delete m;
  unsetenv("NBT_CDS_DIR");
}

}  // namespace

/* 4つのテストを順に実行する。1つでも失敗すれば、その場で終了する。 */
int main() {
  test_pads();
  test_controller();
  test_keyboard();
  test_car_data();
  printf("NES CONTROLS: ALL TESTS PASSED\n");
  return 0;
}
