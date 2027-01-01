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
 * どちらも下のボタンで、ファミコンの B にあたる。左と上のボタンは
 * 連射 B・連射 A の位置だが、FCEUmm コアの連射ボタン（X・Y）は
 * fceumm_turbo_enable の既定が None で不活性だったため、ここでは
 * B・A そのものに寄せ、連射は設定 turbo_b・turbo_a（下の kTurbo）で
 * B・A 自体にかける。連射 off のときは B・A の予備ボタンになる。 */
const Binding kPadButtons[] = {{NBT_GAMEPAD_SOUTH, RETRO_DEVICE_ID_JOYPAD_B},
                               {NBT_GAMEPAD_EAST, RETRO_DEVICE_ID_JOYPAD_A},
                               {NBT_GAMEPAD_WEST, RETRO_DEVICE_ID_JOYPAD_B},
                               {NBT_GAMEPAD_NORTH, RETRO_DEVICE_ID_JOYPAD_A},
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
 * 使う）。MEDIA がセレクト、OPTION がスタート。ただし実車では MEDIA が
 * 効かない場合があった（2027-01-01）ため、お気に入りキー3番＝セレクト、
 * 4番＝スタートも併設する。お気に入りキー1・2番は連射 B・連射 A。MENU、または BACK の長押しでメニューを開き、さらに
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
                                   {NBT_CONTROLLER_FAVOURITE(0), RETRO_DEVICE_ID_JOYPAD_B},
                                   {NBT_CONTROLLER_FAVOURITE(1), RETRO_DEVICE_ID_JOYPAD_A},
                                   {NBT_CONTROLLER_FAVOURITE(2), RETRO_DEVICE_ID_JOYPAD_SELECT},
                                   {NBT_CONTROLLER_FAVOURITE(3), RETRO_DEVICE_ID_JOYPAD_START}};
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
                         {'a', RETRO_DEVICE_ID_JOYPAD_B},
                         {'s', RETRO_DEVICE_ID_JOYPAD_A},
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
 * 車両信号はパッド・コントローラー・キーボードと並ぶ4つ目の入力源。
 * ただし車両信号とUSBゲームパッドは設定 input_mode（release/
 * package.args）で切り替える。auto（既定）はパッドがつながっていれば
 * パッド、なければ車両信号。car は車両信号だけ、pad はパッドだけ。
 * iDrive コントローラー（スタート・セレクト・メニュー）とキーボードは
 * どのモードでも効く。
 *
 * 割り当ての考え方。レベル規則（kLevelHigh・kLevelLow）は値がしきい値
 * を超えている間、値一致規則（kLevelEqual）は値がしきい値と等しい間
 * アクションを押し続け、エッジ規則（kEdgeUp・kEdgeDown）は値が上がった・
 * 下がった瞬間に pulse_ms だけ押す。
 *
 * ステアリング角はアナログ値なので、しきい値（既定 ±10°）を超えたら
 * 左右のデジタル入力にする。符号は実車で確定した（2026-12-28、
 * エンジンON・Pの計測ログ）：右に切れた状態で angle=-22.3°、つまり
 * 負が右、正が左。当初の想定と逆だったため、kLevelLow（負側）を右、
 * kLevelHigh（正側）を左にしている。しきい値は設定 steer_angle
 * （release/package.args、1/3/5/10/30/60°の6選択肢。設定の選択肢は
 * 最大6つで1°刻みはできないため、小さい側を細かくした。エンジンOFF
 * ではハンドルが重く大きく切れないので、小さなしきい値が要る）で
 * 左右対称に変えられる。設定が無い・数値でないときは既定の ±10°。
 *
 * アクセル position も実測で範囲が分かった。全開でも最大26で、
 * 0〜100%ではない（当初のしきい値20では全開付近でしか A が入らず、
 * F1 Raceで2km/h止まりだった）。しきい値は設定 accel_threshold
 * （release/package.args、1/2/3/5/8/12、既定3）で変えられる。浅い
 * 踏み込みで反応させたいときは小さい値を選ぶ。なおエンジンを切ると
 * acceleratorPedal の更新自体が止まり、アクセルは反応しなくなる
 * （2026-12-28実測。エンジンONでは反応する）。車両入力でアクセルを
 * 使うときはエンジンONが前提になる。ブレーキ
 * brakeContact は真偽値ではなく、踏んでいないとき16、踏むと19〜23
 * だった（当初の0.5では B が常時ONになっていた）。しきい値は18。
 *
 * 上下は方向指示レバーで入れる。controls.turnSignal は左が1、右が2
 * と実測で確定した（2026-12-28、両方向とも反応）。操作感覚として
 * 左（1）の間は下、右（2）の間は上を押し続けるレベル入力にするので、
 * レバーを保持している間だけ入力が入る。マニュアルモードのシフト操作（ギアの値が下がれば上、
 * 上がれば下を150msパルス）も残してあるが、Pレンジではマニュアル
 * モードへ物理的に移行できず、パドルを引いても driving.gear は3（P）
 * のまま動かなかった（2026-12-28実測）。Dで止まっているときの
 * マニュアル操作で効く可能性のために残す。P→R→N→D のような
 * セレクターの移動も値の変化としては同じ規則で拾う。ギアの値は変化
 * だけを見るので、ゲートは P の値に依存しない。スタートとセレクトは
 * コントローラーに残す。CarData の信号一覧にそれらにあたる車両信号は
 * なく、パドルシフト単独の信号も存在しない。
 *
 * 計測用の候補信号（shiftIndicator / mode / mode35up /
 * cruiseControl）は2026-12-28の実測で役割を終えたので外した。
 * Debug log ONのときの生値記録（SDK側）は残っているので、次に
 * しきい値を疑うときは同じ手順で測れる。 */
const nbt::frontend::CarDataRule kCarDataRules[] = {
    {"driving.steeringWheel", "angle", nbt::frontend::CarDataRule::kLevelLow, -10.0,
     RETRO_DEVICE_ID_JOYPAD_RIGHT, 0, "steer_angle", -1.0},
    {"driving.steeringWheel", "angle", nbt::frontend::CarDataRule::kLevelHigh, 10.0,
     RETRO_DEVICE_ID_JOYPAD_LEFT, 0, "steer_angle", 1.0},
    {"controls.turnSignal", "turnSignal", nbt::frontend::CarDataRule::kLevelEqual, 1.0,
     RETRO_DEVICE_ID_JOYPAD_DOWN, 0, NULL, 0},
    {"controls.turnSignal", "turnSignal", nbt::frontend::CarDataRule::kLevelEqual, 2.0,
     RETRO_DEVICE_ID_JOYPAD_UP, 0, NULL, 0},
    {"driving.gear", "gear", nbt::frontend::CarDataRule::kEdgeDown, 0,
     RETRO_DEVICE_ID_JOYPAD_UP, 150, NULL, 0},
    {"driving.gear", "gear", nbt::frontend::CarDataRule::kEdgeUp, 0,
     RETRO_DEVICE_ID_JOYPAD_DOWN, 150, NULL, 0},
    {"driving.acceleratorPedal", "position", nbt::frontend::CarDataRule::kLevelHigh, 3.0,
     RETRO_DEVICE_ID_JOYPAD_A, 0, "accel_threshold", 1.0},
    {"driving.brakeContact", "brakeContact", nbt::frontend::CarDataRule::kLevelHigh, 18.0,
     RETRO_DEVICE_ID_JOYPAD_B, 0, NULL, 0},
};
const nbt::frontend::CarDataGate kCarDataGates[] = {
    {"driving.speedActual", "speedActual", 0.0},
};
const nbt::frontend::CarDataProfile kCarData = {
    kCarDataRules, sizeof(kCarDataRules) / sizeof(kCarDataRules[0]), kCarDataGates,
    sizeof(kCarDataGates) / sizeof(kCarDataGates[0])};

/* A・B の連射。設定 turbo_a・turbo_b（release/package.args、
 * off/10/15/20/30、既定 off）を A・B で独立に選ぶ。押している間、
 * 入力源を問わず（アクセル・ブレーキ、パッド、コントローラー、
 * キーボード）毎秒その回数、1フレームだけ ON のパルスになる。
 * off は通常の保持。連射ボタンの位置（パッド左・上、お気に入り
 * 1・2、キー a・s）も B・A に寄せてあるので同じ連射が効く。 */
const nbt::frontend::TurboRule kTurbo[] = {
    {RETRO_DEVICE_ID_JOYPAD_A, "turbo_a"},
    {RETRO_DEVICE_ID_JOYPAD_B, "turbo_b"},
};

/* D レンジの警告。driving.gear は P=3・R=2・N=1（実測と文書）で、
 * D は 4〜14（MOST GearBox の文書。マニュアル段数を含む）。4 以上に
 * なったら画面上に警告を出し、P（3）に戻るまで消さない（D→N→R と
 * 経由しても維持するラッチ）。車両入力のゲート（速度 0）や
 * input_mode とは無関係に出す。警告は車両状態のものだからで、
 * Input=pad でも、走り出して車両入力が切れても表示は続く。
 * フォントは ASCII のみなので警告文は英語の短文。 */
const nbt::frontend::CarDataWarning kDriveWarning = {
    "driving.gear", "gear", 4.0, 3.0, "WARNING: IN DRIVE", "Play only in a safe place"};

/* アプリの入力はこの4つ。パッドは全ファミリーで同じ対応表を使う。
 * 次の3つは車両信号とパッドの切り替え設定（上のコメント参照）、
 * その次が連射、最後が D レンジ警告。 */
const Profiles kProfiles = {{&kPad, &kPad, &kPad, &kPad},
                            &kController,
                            &kKeyboard,
                            &kCarData,
                            "input_mode",
                            "car",
                            "pad",
                            kTurbo,
                            sizeof(kTurbo) / sizeof(kTurbo[0]),
                            &kDriveWarning};

}  // namespace

const nbt::frontend::Profiles& controls() {
  return kProfiles;
}

}  // namespace nes
