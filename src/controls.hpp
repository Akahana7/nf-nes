// SPDX-License-Identifier: MPL-2.0
/* ファミコンのコントローラを、USB ゲームパッド・iDrive コントローラー・
 * デスクトップのキーボード・車両信号の4つの入力源に割り当てた対応表。
 * 実際の割り当ては src/controls.cpp にある。 */
#ifndef NBT_NES_CONTROLS_HPP
#define NBT_NES_CONTROLS_HPP

#include "nbt/frontend/pad_profiles.hpp"

namespace nes {

/* ゲームパッドは機種（ファミリー）ごとに、ファミコンのコントローラの配置
 * をボタンの「位置」で合わせる。下のボタンが B、右のボタンが A。
 * 左と上のボタンは連射 B・連射 A の位置だが、B・A そのものに寄せ、
 * 連射は設定 turbo_b・turbo_a で B・A 自体にかける（FCEUmm コアの
 * 連射ボタン X・Y は既定で不活性だったため）。アクションは
 * すべて RETRO_DEVICE_ID_JOYPAD_* で、ポート 0（1人目）のものである。 */
const nbt::frontend::Profiles& controls();

}  // namespace nes

#endif /* NBT_NES_CONTROLS_HPP */
