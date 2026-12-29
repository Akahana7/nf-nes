# SPDX-License-Identifier: MPL-2.0
"""デスクトップビルドを、NBT Manager が動かすのと同じ形で試すテスト。
ヘルスチェック（画面なし）、Xvfb 上でのユーザー起動（iDrive コントローラー
のソケット付き）、署名付きパッケージの宣言内容、NOTICE の鮮度を確認する。"""

import os
from pathlib import Path
import re
import select
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
APP = Path(os.environ.get("NBT_NES_APP", ROOT / "build/nbt-nes-host"))
MGR_DIR = Path(os.environ.get("NBT_MGR_DIR", ROOT.parent / "manager"))
SDK_DIR = Path(os.environ.get("NBT_SDK_DIR", ROOT.parent / "sdk"))
FORM = os.environ.get("NBT_APP_FORM", "module")  # Makefile の FORM

# コントローラのキーのビット位置。SDK の nbt/controller_wire.h と同じ。
BACK = 1 << 2
PUSH = 1 << 0
MENU = 1 << 1
TILT_DOWN = 1 << 9


def cartridge():
    """テストが作る最小の NROM ゲーム。16 KiB の PRG ROM に、リセット後に
    ずっとその場で回り続けるだけのコードを入れる。ゲームそのものではなく、
    コアが動いて画面が出ることを確かめるためのもの。著作権のあるバイトは
    含まない。"""
    prg = bytearray(16 * 1024)
    code = bytes([0x78, 0xD8, 0xA2, 0xFF, 0x9A, 0x4C, 0x05, 0x80])
    prg[:len(code)] = code  # SEI, CLD, LDX #$FF, TXS, JMP $8005（自分自身へ）
    prg[0x3FFA:0x3FFC] = b"\x00\x80"  # NMI ベクタ → $8000
    prg[0x3FFC:0x3FFE] = b"\x00\x80"  # リセットベクタ → $8000
    prg[0x3FFE:0x4000] = b"\x00\x80"  # IRQ ベクタ → $8000
    # iNES ヘッダ。PRG ROM は 16 KiB バンク 1 個、CHR ROM は 0
    # （CHR RAM を使う）。
    header = b"NES\x1a" + bytes([1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    return header + bytes(prg)


def controller_state(sequence, keys=0, rotation=0):
    # コントローラのワイヤ形式（16 バイト、リトルエンディアン）のパケット。
    # 先頭はマジック 0x43（'C'）・バージョン 1・接続中 1・予備 0、続いて
    # 通し番号・押されているキー・ノブの回転量。SDK の
    # nbt_controller_wire_encode と同じ並び。
    return struct.pack("<BBBBIIi", 0x43, 1, 1, 0, sequence, keys, rotation)


def xvfb():
    # 仮想 X サーバーを立てる。-displayfd で選ばれたディスプレイ番号を
    # パイプから読んで返す。画面は 1280x480（実機の画面と同じ大きさ）。
    r, w = os.pipe()
    proc = subprocess.Popen(
        ["Xvfb", "-displayfd", str(w), "-screen", "0", "1280x480x24", "-nolisten", "tcp"],
        pass_fds=(w,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(w)
    number = b""
    while not number.endswith(b"\n"):
        ready, _, _ = select.select([r], [], [], 10)
        chunk = os.read(r, 1) if ready else b""
        if not chunk:
            break
        number += chunk
    os.close(r)
    return proc, ":" + number.decode().strip()


class App:
    """アプリ本体。標準エラー出力を1行ずつ読む。"""

    def __init__(self, env, args=(), pass_fds=()):
        # 環境変数の NBT_* をいったん全部除けてから、テストが渡すものだけを
        # 入れる。実行環境に残っている設定がテストに紛れ込まないようにする。
        full = {k: v for k, v in os.environ.items() if not k.startswith("NBT_")}
        full.update(env)
        self.proc = subprocess.Popen([str(APP), *args], stdout=subprocess.DEVNULL,
                                     stderr=subprocess.PIPE, env=full, pass_fds=pass_fds)
        self.lines, self.seen, self.buf = [], [], b""

    def wait(self, pattern, timeout=20.0):
        # ログに pattern に合う行が出るまで待つ。出なければ、直近 30 行を
        # 付けて失敗させる。すでに出た行は二度と見ない。
        regex, deadline = re.compile(pattern), time.monotonic() + timeout
        while True:
            while b"\n" in self.buf:
                raw, self.buf = self.buf.split(b"\n", 1)
                line = raw.decode(errors="replace")
                self.lines.append(line)
                self.seen.append(line)
            for i, line in enumerate(self.lines):
                if regex.search(line):
                    del self.lines[: i + 1]
                    return line
            fd = self.proc.stderr.fileno()
            left = deadline - time.monotonic()
            ready, _, _ = select.select([fd], [], [], max(0.0, left)) if left > 0 else ([], [], [])
            chunk = os.read(fd, 4096) if ready else b""
            if not chunk:
                raise AssertionError(f"no line matching {pattern!r}; saw {self.seen[-30:]!r}")
            self.buf += chunk

    def stop(self, sig=signal.SIGTERM):
        """`sig` を送り（None なら送らず終わるのを待つだけ）、終了コードを返す。"""
        if sig is not None and self.proc.poll() is None:
            self.proc.send_signal(sig)
        _, err = self.proc.communicate(timeout=20)
        self.buf += err
        return self.proc.returncode


@unittest.skipUnless(os.access(APP, os.X_OK), f"{APP} not built")
class CheckLaunchTest(unittest.TestCase):
    def test_reports_ready_without_a_window(self):
        """NBT Manager がインストール直後や更新直後に動かすヘルスチェックと
        同じ形。画面なしで、--ready-fd に準備完了を出し、ハートビートを
        送り、SIGTERM で終了コード 0 で終わる。"""
        with tempfile.TemporaryDirectory() as data:
            lease_fd = os.open(Path(data) / "lease", os.O_CREAT | os.O_RDWR, 0o600)
            rfd, wfd = os.pipe()
            env = {"NBT_LAUNCH": "check", "NBT_DATA_DIR": data}
            app = App(env, ["--ready-fd", str(wfd), "--lease-fd", str(lease_fd)], (wfd, lease_fd))
            os.close(wfd)
            try:
                app.wait(r"stage: check")
                for _ in range(2):  # 準備完了、続いてハートビート
                    readable, _, _ = select.select([rfd], [], [], 5.0)
                    self.assertEqual(os.read(rfd, 1) if readable else b"", b"R")
                self.assertEqual(app.stop(), 0, app.seen[-20:])
            finally:
                if app.proc.poll() is None:
                    app.proc.kill()
                os.close(rfd)
                os.close(lease_fd)


@unittest.skipUnless(os.access(APP, os.X_OK), f"{APP} not built")
@unittest.skipUnless(shutil.which("Xvfb"), "Xvfb not installed")
class UserLaunchTest(unittest.TestCase):
    def setUp(self):
        # 仮想画面と、アプリ側・テスト側のコントローラ用ソケット対を用意する。
        self.tmp = Path(tempfile.mkdtemp(prefix="nbt-nes-"))
        self.x, self.display = xvfb()
        self.controller_app, self.controller = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)

    def tearDown(self):
        # 仮想画面を止め、一時フォルダを消す。
        self.controller_app.close()
        self.controller.close()
        self.x.terminate()
        self.x.wait(timeout=5)
        shutil.rmtree(self.tmp, ignore_errors=True)

    def start(self, **settings):
        # ユーザー起動の環境変数。画面なしでは音を出さず、ソフトウェア描画に
        # する。設定は NBT_SETTING_<名前> の環境変数で渡す。起動したら
        # 「core FCEUmm 」のログを待って、コアが読み込まれたことを確かめる。
        env = {
            "NBT_LAUNCH": "user", "DISPLAY": self.display, "LIBGL_ALWAYS_SOFTWARE": "1",
            "NBT_NO_AUDIO": "1", "NBT_DATA_DIR": str(self.tmp),
            "NBT_BRIDGE_CAPS": "show,controller",
            "NBT_CONTROLLER_FD": str(self.controller_app.fileno()),
        }
        env.update({"NBT_SETTING_" + k.upper(): v for k, v in settings.items()})
        app = App(env, pass_fds=(self.controller_app.fileno(),))
        self.addCleanup(lambda: app.proc.poll() is None and app.proc.kill())
        app.wait(r"core FCEUmm ")
        # コントローラは、全キーが離れた状態を一度見てからでないと、押しを
        # 数え始めない。そのため最初に「何も押されていない」状態を送る。
        self.seq = 1
        self.controller.send(controller_state(self.seq))
        return app

    def tap(self, keys):
        # キーを押して 0.15 秒待ち、離して 0.15 秒待つ。通し番号を進めながら。
        self.seq += 1
        self.controller.send(controller_state(self.seq, keys))
        time.sleep(0.15)
        self.seq += 1
        self.controller.send(controller_state(self.seq))
        time.sleep(0.15)

    def test_it_runs_and_stops_when_asked(self):
        # 起動して少し待ち、まだ動いていることと、SIGTERM で終了コード 0 で
        # 終わることを確かめる。debug_log を on にして、失敗したときにログが
        # 見られるようにする。
        app = self.start(debug_log="on")
        time.sleep(0.5)
        self.assertIsNone(app.proc.poll())
        self.assertEqual(app.stop(), 0, app.seen[-20:])

    def test_quitting_from_the_empty_list(self):
        # ゲームがないとき、一覧の項目は Quit だけ。PUSH で選ぶと終了する。
        # BACK はここではメニューで「戻る」になるので、終了のジェスチャには
        # ならない（マッパーには届かない）。
        app = self.start()
        self.tap(PUSH)
        self.assertEqual(app.stop(None), 0, app.seen[-20:])


@unittest.skipUnless(os.access(APP, os.X_OK), f"{APP} not built")
@unittest.skipUnless(shutil.which("Xvfb"), "Xvfb not installed")
class PlayTest(unittest.TestCase):
    def setUp(self):
        # files フォルダにテスト用ゲーム 1 本と、ゲームではない notes.txt を
        # 置く。data フォルダはセーブやステートの保存先。画面とコントローラ
        # のソケット対も用意する。
        self.tmp = Path(tempfile.mkdtemp(prefix="nbt-nes-"))
        self.files, self.data = self.tmp / "files", self.tmp / "data"
        self.files.mkdir(mode=0o700)
        self.data.mkdir(mode=0o700)
        (self.files / "Test Game.nes").write_bytes(cartridge())
        (self.files / "notes.txt").write_bytes(b"not a game")
        self.x, self.display = xvfb()
        self.controller_app, self.controller = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
        self.seq = 0

    def tearDown(self):
        # 仮想画面を止め、一時フォルダを消す。
        self.controller_app.close()
        self.controller.close()
        self.x.terminate()
        self.x.wait(timeout=5)
        shutil.rmtree(self.tmp, ignore_errors=True)

    def start(self, **settings):
        # ユーザー起動の環境変数。files フォルダ（ゲーム置き場）と data
        # フォルダ（セーブ置き場）も渡す。あとは UserLaunchTest.start と同じ。
        env = {
            "NBT_LAUNCH": "user", "DISPLAY": self.display, "LIBGL_ALWAYS_SOFTWARE": "1",
            "NBT_NO_AUDIO": "1", "NBT_FILES_DIR": str(self.files), "NBT_DATA_DIR": str(self.data),
            "NBT_BRIDGE_CAPS": "show,controller",
            "NBT_CONTROLLER_FD": str(self.controller_app.fileno()),
        }
        env.update({"NBT_SETTING_" + k.upper(): v for k, v in settings.items()})
        app = App(env, pass_fds=(self.controller_app.fileno(),))
        self.addCleanup(lambda: app.proc.poll() is None and app.proc.kill())
        app.wait(r"core FCEUmm ")
        # コントローラは、全キーが離れた状態を一度見てからでないと、押しを
        # 数え始めない。そのため最初に「何も押されていない」状態を送る。
        self.seq = 1
        self.controller.send(controller_state(self.seq))
        return app

    def tap(self, keys):
        # キーを押して 0.15 秒待ち、離して 0.15 秒待つ。通し番号を進めながら。
        self.seq += 1
        self.controller.send(controller_state(self.seq, keys))
        time.sleep(0.15)
        self.seq += 1
        self.controller.send(controller_state(self.seq))
        time.sleep(0.15)

    def hold(self, keys, seconds):
        # キーを押したまま seconds 秒待つ（離さない）。
        self.seq += 1
        self.controller.send(controller_state(self.seq, keys))
        time.sleep(seconds)

    def menu(self, downs):
        """ポーズメニュー（MENU）を開き、`downs` 項目だけ下へ進んで選ぶ。"""
        self.tap(MENU)
        for _ in range(downs):
            self.tap(TILT_DOWN)
        self.tap(PUSH)

    def test_a_game_runs_and_a_state_saves_and_loads(self):
        # ゲームを1本だけ選んで起動し（notes.txt はゲームではない）、
        # 256x224・60fps 前後で動くことをログで確かめる。メニューで
        # ステートをセーブし、ファイルができたこと、ロードできたこと、
        # 終了コード 0、最後に遊んだゲーム名が記録されることを確かめる。
        app = self.start()
        self.tap(PUSH)  # 唯一のゲーム。notes.txt はゲームではない
        app.wait(r"game: 256x224, 60\.\d+ fps")
        self.menu(1)  # ステートをセーブ
        app.wait(r"State saved in slot 1")
        state = self.data / "states" / "Test Game.nes.state1"
        self.assertGreater(state.stat().st_size, 1000)
        self.menu(2)  # ステートをロード
        app.wait(r"State of slot 1 loaded")
        self.assertEqual(app.stop(), 0)
        self.assertEqual((self.data / "last-game").read_bytes(), b"Test Game.nes")

    def test_the_region_setting_reaches_the_core(self):
        # region 設定がコアまで届くこと。pal なら 50fps 前後で動く。
        app = self.start(region="pal")
        self.tap(PUSH)
        app.wait(r"game: 256x224, 50\.\d+ fps")
        self.assertEqual(app.stop(), 0)

    def test_a_long_back_hold_quits(self):
        # ゲーム中に BACK を押すと、まずポーズメニューが開き、さらに長く
        # 押すと終了する。ホストはこのとき何もログを出さない。
        app = self.start()
        self.tap(PUSH)
        app.wait(r"game: 256x224, 60\.\d+ fps")
        self.hold(BACK, 2.0)
        self.assertEqual(app.stop(None), 0, app.seen[-20:])


class PackageTest(unittest.TestCase):
    def test_the_package_declares_its_bridge_and_settings(self):
        """パッケージの宣言が正しいこと。Makefile の FORM で make package
        し、使い捨ての鍵で署名して nbt-verify で確かめる。runner 形式
        （module・guest）ならブリッジ 1.11 と `runner`、native なら
        ブリッジ 1.5 で `runner` は付かない。"""
        verify = MGR_DIR / "build" / "nbt-verify"
        if not (MGR_DIR / "tools/package.py").exists() or not verify.exists():
            self.skipTest("the manager's tools/package.py or build/nbt-verify is missing")
        if not shutil.which("openssl"):
            self.skipTest("openssl is missing")
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            key, public = tmp / "app.key", tmp / "app.pub"
            # 署名用の鍵はテストのたびに作り直す使い捨てのもの
            # （本物の開発者鍵は使わない）。
            subprocess.run(["openssl", "genrsa", "-out", key, "3072"], check=True, capture_output=True)
            subprocess.run(["openssl", "rsa", "-in", key, "-pubout", "-out", public], check=True,
                           capture_output=True)
            # ペイロードの代わり。ARM の ELF ヘッダだけのダミー。runner 形式
            # では、パッケージャが求める SDK の NBT ABI ノートを付ける。
            elf = bytearray(52)
            elf[:7] = b"\x7fELF\x01\x01\x01"
            if FORM == "native":
                # native は実行ファイル（ET_EXEC、ARM）のヘッダにする。
                elf[16:20] = b"\x02\x00\x28\x00"
                binary, payload = tmp / "stand-in", bytes(elf)
            else:
                note = struct.pack("<III", 4, 12, 1) + b"NBT\0" + struct.pack("<III", 1, 1, 1)
                struct.pack_into("<HHI", elf, 16, 3, 40, 1)
                struct.pack_into("<I", elf, 28, 52)
                struct.pack_into("<HHH", elf, 40, 52, 32, 1)
                phdr = struct.pack("<IIIIIIII", 4, 84, 0, 0, len(note), len(note), 4, 4)
                binary, payload = tmp / "stand-in.so", bytes(elf) + phdr + note
            binary.write_bytes(payload)
            # make package に、作ったダミーと使い捨ての鍵を渡す。バージョンと
            # シーケンスはテスト用の値。
            subprocess.run(["make", "-s", "-C", str(ROOT), "package", f"FORM={FORM}", f"BUILD_DIR={tmp}",
                            f"PACKAGE_INPUT={binary}", f"APP_KEY={key}", f"NBT_MGR_DIR={MGR_DIR}",
                            f"NBT_SDK_DIR={SDK_DIR}", "APP_VERSION=0.1.0", "APP_SEQ=1000"],
                           check=True, capture_output=True)
            out = subprocess.run([str(verify), str(tmp / "nes-0.1.0.nbt"), str(public), "nes",
                                  "nbt_6.5_armv7"], check=True, capture_output=True, text=True).stdout
            # nbt-verify の出力に、アプリ名・ブリッジ・car-data の宣言があること。
            self.assertIn("app=nes\n", out)
            if FORM == "native":
                self.assertIn("bridge=1.5\n", out)
                self.assertIn("bridge-uses=show,controller\n", out)
            else:
                self.assertIn("bridge=1.11\n", out)
                self.assertIn("bridge-uses=show,controller,files,runner\n", out)
            self.assertIn("bridge-optional=status,live-settings,gamepad,companion,car-data\n", out)
            self.assertIn("bridge-cds=driving.steeringWheel,controls.turnSignal,driving.gear,"
                          "driving.acceleratorPedal,driving.brakeContact,driving.speedActual\n",
                          out)


class NoticeTest(unittest.TestCase):
    def test_the_notices_are_current(self):
        # legal/NOTICE.txt が最新かどうかを、tools/make_notice.py --check
        # で確かめる。NBT ツールチェーンがなくて picolibc の NOTICE が
        # なければ、この環境では確かめられないのでスキップする。
        if not (SDK_DIR / "tools/third_party_notices.py").exists():
            self.skipTest("no SDK checkout for its notices")
        check = subprocess.run([sys.executable, str(ROOT / "tools/make_notice.py"), "--check"],
                               env=dict(os.environ, NBT_SDK_DIR=str(SDK_DIR)),
                               capture_output=True, text=True)
        if check.returncode and "no picolibc notices" in check.stderr:
            self.skipTest("no NBT toolchain for its notices")
        self.assertEqual(check.returncode, 0, check.stderr)


if __name__ == "__main__":
    unittest.main()
