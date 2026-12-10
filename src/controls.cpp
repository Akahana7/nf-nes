// SPDX-License-Identifier: MPL-2.0
#include "controls.hpp"

#include <stddef.h>

#include "libretro.h"
#include "nbt/app/video.hpp"

namespace nes {

namespace {

using nbt::frontend::Binding;
using nbt::frontend::ControllerProfile;
using nbt::frontend::KeyboardProfile;
using nbt::frontend::PadProfile;
using nbt::frontend::Profiles;

/* ゲームパッドのボタンは「位置」で名前を付けるので、1つの対応表がどの
 * 機種でもそのまま使える。Xbox の A、DualShock・DualSense の Cross は
 * どちらも下のボタンで、ファミコンの B にあたる。 */
const Binding kPadButtons[] = {{NBT_GAMEPAD_SOUTH, RETRO_DEVICE_ID_JOYPAD_B},
                               {NBT_GAMEPAD_EAST, RETRO_DEVICE_ID_JOYPAD_A},
                               {NBT_GAMEPAD_WEST, RETRO_DEVICE_ID_JOYPAD_Y},
                               {NBT_GAMEPAD_NORTH, RETRO_DEVICE_ID_JOYPAD_X},
                               {NBT_GAMEPAD_VIEW, RETRO_DEVICE_ID_JOYPAD_SELECT},
                               {NBT_GAMEPAD_MENU, RETRO_DEVICE_ID_JOYPAD_START},
                               {NBT_GAMEPAD_UP, RETRO_DEVICE_ID_JOYPAD_UP},
                               {NBT_GAMEPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_DOWN},
                               {NBT_GAMEPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_LEFT},
                               {NBT_GAMEPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_RIGHT}};

/* 左スティックは十字キーとして扱う。ファミコンのパッドにショルダー
 * ボタンはないので、左右のトリガーは何も割り当てない。
 *
 * Menu ボタンはゲームのスタートにする。ファミコンのゲームはタイトル画面
 * でスタートを押さないと始まらないし、ゲーム内のポーズもスタートだから
 * だ。エミュレータのメニュー（セーブ／ロード／終了など）はその代わりに
 * View と Menu の同時押し（Share/Create と Options）、または Xbox
 * ボタン・PS ボタン（Guide）単独で開く。 */
const PadProfile kPad = {kPadButtons,
                         sizeof(kPadButtons) / sizeof(kPadButtons[0]),
                         RETRO_DEVICE_ID_JOYPAD_UP,
                         RETRO_DEVICE_ID_JOYPAD_DOWN,
                         RETRO_DEVICE_ID_JOYPAD_LEFT,
                         RETRO_DEVICE_ID_JOYPAD_RIGHT,
                         nbt::frontend::kNoAction,
                         nbt::frontend::kNoAction,
                         NBT_GAMEPAD_VIEW | NBT_GAMEPAD_MENU,
                         NBT_GAMEPAD_GUIDE};

/* iDrive コントローラー。押し込みが A、BACK のタップが B、チルト（倒す）
 * が十字キー、ノブはゲーム中は何もしない（メニューでは項目の移動に
 * 使う）。MEDIA がセレクト、OPTION がスタート。お気に入りキー1・2番は
 * 連射 B・連射 A。MENU、または BACK の長押しでメニューを開き、さらに
 * 長く押すと終了する。150 はノブの1段がアクションを保持する時間
 * （ミリ秒）。ここではノブに割り当てがないので、ゲーム中は使われない。
 *
 * OPTION をスタート、MENU をメニューと分けるのは、働く層が違うから。
 * OPTION はゲームに送るファミコンのスタートボタンで、タイトル画面で
 * ゲームを始めるためと、ゲーム内のポーズのために必要。MENU はゲームに
 * は送らず、ゲームを止めてエミュレータのメニュー（セーブ／ロード／
 * 終了など）を開くホスト側の操作である。ファミコンではスタートが
 * ゲーム内ポーズを兼ねるので、どちらも「ポーズ」に見えるが、別のもの。 */
const Binding kControllerKeys[] = {{NBT_CONTROLLER_PUSH, RETRO_DEVICE_ID_JOYPAD_A},
                                   {NBT_CONTROLLER_TILT_UP, RETRO_DEVICE_ID_JOYPAD_UP},
                                   {NBT_CONTROLLER_TILT_DOWN, RETRO_DEVICE_ID_JOYPAD_DOWN},
                                   {NBT_CONTROLLER_TILT_LEFT, RETRO_DEVICE_ID_JOYPAD_LEFT},
                                   {NBT_CONTROLLER_TILT_RIGHT, RETRO_DEVICE_ID_JOYPAD_RIGHT},
                                   {NBT_CONTROLLER_MEDIA, RETRO_DEVICE_ID_JOYPAD_SELECT},
                                   {NBT_CONTROLLER_OPTION, RETRO_DEVICE_ID_JOYPAD_START},
                                   {NBT_CONTROLLER_FAVOURITE(0), RETRO_DEVICE_ID_JOYPAD_Y},
                                   {NBT_CONTROLLER_FAVOURITE(1), RETRO_DEVICE_ID_JOYPAD_X}};
const ControllerProfile kController = {kControllerKeys,
                                       sizeof(kControllerKeys) / sizeof(kControllerKeys[0]),
                                       nbt::frontend::kNoAction,
                                       nbt::frontend::kNoAction,
                                       150,
                                       RETRO_DEVICE_ID_JOYPAD_B,
                                       NBT_CONTROLLER_MENU};

/* デスクトップ（開発・動作確認用）。矢印キーが十字キー、Z が B、X が A、
 * A キーが連射 B、S キーが連射 A、Return がスタート、右 Shift が
 * セレクト。Escape でメニューを開く。 */
const Binding kKeys[] = {{'z', RETRO_DEVICE_ID_JOYPAD_B},
                         {'x', RETRO_DEVICE_ID_JOYPAD_A},
                         {'a', RETRO_DEVICE_ID_JOYPAD_Y},
                         {'s', RETRO_DEVICE_ID_JOYPAD_X},
                         {nbt::app::kHostKeyReturn, RETRO_DEVICE_ID_JOYPAD_START},
                         {nbt::app::kHostKeyRightShift, RETRO_DEVICE_ID_JOYPAD_SELECT},
                         {nbt::app::kHostKeyUp, RETRO_DEVICE_ID_JOYPAD_UP},
                         {nbt::app::kHostKeyDown, RETRO_DEVICE_ID_JOYPAD_DOWN},
                         {nbt::app::kHostKeyLeft, RETRO_DEVICE_ID_JOYPAD_LEFT},
                         {nbt::app::kHostKeyRight, RETRO_DEVICE_ID_JOYPAD_RIGHT}};
const KeyboardProfile kKeyboard = {kKeys, sizeof(kKeys) / sizeof(kKeys[0]),
                                   nbt::app::kHostKeyEscape};

/* 車両信号をゲームの入力にする。使うのは車が止まっているときだけ。
 * ゲートは速度だけ（driving.speedActual が 0）で開き、値が取れない
 * ときは閉じたままになる（フェイルクローズド）。アプリは Kl.R か
 * エンジン停止の Kl.15 のどちらかで使う前提なので、エンジンが止まって
 * いるときにアプリが動いており、速度が 0 なら車は動かない。走り出すと
 * （速度が 0 より大きくなると）ゲートが閉じて車両入力は無効になる。
 * 車両信号はパッド・コントローラー・キーボードと並ぶ4つ目の入力源で、
 * どれか1つが押していればそのアクションが押されたことになる。
 *
 * 割り当ての考え方。レベル規則（kLevelHigh・kLevelLow）は値がしきい値
 * を超えている間アクションを押し続け、エッジ規則（kEdgeUp・kEdgeDown）
 * は値が上がった・下がった瞬間に pulse_ms だけ押す。ステアリング角は
 * アナログ値なので ±30°をしきい値にして左右のデジタル入力にする
 * （しきい値より小さなハンドルのブレでは反応しない）。アクセルも
 * 踏み込み量（0〜100%）のアナログ値なので、20%以上で A ボタンにする。
 * ブレーキはオン／オフだけなので、そのまま B ボタンになる（0.5 という
 * しきい値は、0 か 1 の値で 1 を拾うためのもの）。ギアは段数そのもの
 * ではなく「変化」を使う。段数が上がれば上、下がれば下で、150ms だけ
 * 押したことにする（押しっぱなしではなく一瞬の押下として扱うため。
 * コントローラーのノブと同じ長さ）。ギアの値は変化だけを見るので、
 * ゲートは P の値に依存しない（P の値は CarData の資料に明記がなく
 * 推定のもの）。スタートとセレクトはコントローラーに残す。CarData の
 * 信号一覧にそれらにあたる車両信号はなく、パドルシフトの信号も
 * 存在しない。 */
const nbt::frontend::CarDataRule kCarDataRules[] = {
    {"driving.steeringWheel", "angle", nbt::frontend::CarDataRule::kLevelHigh, 30.0,
     RETRO_DEVICE_ID_JOYPAD_RIGHT, 0},
    {"driving.steeringWheel", "angle", nbt::frontend::CarDataRule::kLevelLow, -30.0,
     RETRO_DEVICE_ID_JOYPAD_LEFT, 0},
    {"driving.gear", "gear", nbt::frontend::CarDataRule::kEdgeUp, 0,
     RETRO_DEVICE_ID_JOYPAD_UP, 150},
    {"driving.gear", "gear", nbt::frontend::CarDataRule::kEdgeDown, 0,
     RETRO_DEVICE_ID_JOYPAD_DOWN, 150},
    {"driving.acceleratorPedal", "position", nbt::frontend::CarDataRule::kLevelHigh, 20.0,
     RETRO_DEVICE_ID_JOYPAD_A, 0},
    {"driving.brakeContact", "brakeContact", nbt::frontend::CarDataRule::kLevelHigh, 0.5,
     RETRO_DEVICE_ID_JOYPAD_B, 0},
};
const nbt::frontend::CarDataGate kCarDataGates[] = {
    {"driving.speedActual", "speedActual", 0.0},
};
const nbt::frontend::CarDataProfile kCarData = {
    kCarDataRules, sizeof(kCarDataRules) / sizeof(kCarDataRules[0]), kCarDataGates,
    sizeof(kCarDataGates) / sizeof(kCarDataGates[0])};

/* アプリの入力はこの4つ。パッドは全ファミリーで同じ対応表を使う。 */
const Profiles kProfiles = {{&kPad, &kPad, &kPad, &kPad}, &kController, &kKeyboard, &kCarData};

}  // namespace

const nbt::frontend::Profiles& controls() {
  return kProfiles;
}

}  // namespace nes
