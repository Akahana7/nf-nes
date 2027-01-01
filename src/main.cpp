// SPDX-License-Identifier: MPL-2.0
/* NBT Manager 上の FCEUmm。上流の libretro コアを静的にリンクし、SDK の
 * libretro ホストの上で動かす。ホストがゲーム一覧・セーブ・ステート・
 * ポーズメニュー・コントロールを受け持つので、ここではコアの動かし方
 * だけを決める。コアはゲームファイルを自分で読む（パスを渡す方式。
 * need_fullpath）。FDS の BIOS（disksys.rom）や HD パックは files
 * フォルダから読む（system_in_files）。 */
#include <stddef.h>

#include "controls.hpp"
#include "nbt/retro/host.hpp"

namespace {

/* ホストがゲーム一覧に出すファイルの拡張子。nes・fds・unf・unif。
 * 「rom」はここにはない。FDS の BIOS（disksys.rom）用で、
 * release/package.args の bridge-files で宣言されている。 */
const char* const kExtensions[] = {"nes", "fds", "unf", "unif", NULL};

/* Manager の設定値をコアの変数へ渡す表。1組は「設定の値、コアの値」。
 * コアが挙げている選択肢だけを渡す。見た目と動きを変えるのは
 * リージョン、遊び方を変えるのはスプライト制限。オーバークロックは
 * 設定枠（12上限）をアクセルしきい値に、パレットと NTSC フィルタは
 * 連射 A・B（turbo_a・turbo_b、src/controls.cpp）に譲ったため設定が
 * 無く、コア変数は既定値で固定される（設定が無い変数はコアの既定値
 * になる。表の行は将来設定を戻すときのために残してある）。それ以外
 * もコアの既定値のままにする。 */
const char* const kRegion[] = {"auto", "Auto", "ntsc", "NTSC", "pal", "PAL",
                               "dendy", "Dendy", NULL};
const char* const kPalette[] = {"default", "default", "rgb", "rgb", "pal", "pal",
                                "wavebeam", "wavebeam", NULL};
const char* const kNtscFilter[] = {"disabled", "disabled", "composite", "composite",
                                   "svideo", "svideo", "rgb", "rgb",
                                   "monochrome", "monochrome", NULL};
const char* const kNoSpriteLimit[] = {"disabled", "disabled", "enabled", "enabled", NULL};
/* 設定側の選択肢名 "2x-post" は、パッケージの選択肢名の12文字制限に
 * 合わせた短縮形。コアに渡す値は "2x-Postrender" のまま。 */
const char* const kOverclocking[] = {"disabled", "disabled", "2x-post", "2x-Postrender",
                                     "2x-vblank", "2x-VBlank", NULL};
const nbt::retro::VariableMap kVariables[] = {
    {"region", "fceumm_region", kRegion},
    {"palette", "fceumm_palette", kPalette},
    {"ntsc_filter", "fceumm_ntsc_filter", kNtscFilter},
    {"nospritelimit", "fceumm_nospritelimit", kNoSpriteLimit},
    {"overclocking", "fceumm_overclocking", kOverclocking},
};

}  // namespace

/* ホストの設定を埋めて実行する。ログのタグ・表示名・拡張子・操作の対応表・
 * コア変数・画面比・ファイルの読み方をここで決める。 */
int main(int argc, char** argv) {
  const nbt::retro::HostConfig config = {"nes",
                                         "NES",
                                         "Nintendo Entertainment System",
                                         kExtensions,
                                         &nes::controls(),
                                         kVariables,
                                         sizeof(kVariables) / sizeof(kVariables[0]),
                                         4.0f / 3.0f,
                                         0 /* ゲームファイルをメモリに読み込まない。コアがファイルのパスを受け取って自分で読む */,
                                         true /* FDS の BIOS は files フォルダにある */,
                                         NULL /* ゲームは1ファイルずつ。ゲームフォルダは使わない */,
                                         NULL /* ゲーム一覧はファイル名そのまま */};
  return nbt::retro::run(argc, argv, config);
}
