# DecoTofu-SOEM

Native shared library (`decotofusoem.dll` / `libdecotofusoem.so` / `libdecotofusoem.dylib`) bridging [DecoTofu](https://github.com/mizoguch-ken/DecoTofu) (`jnr-ffi`) and **Simple Open EtherCAT Master (SOEM 2.0)**.
[DecoTofu](https://github.com/mizoguch-ken/DecoTofu)（`jnr-ffi`）と **Simple Open EtherCAT Master (SOEM 2.0)** ライブラリを接続するネイティブ共有ライブラリ（Windows: `decotofusoem.dll`、Linux: `libdecotofusoem.so`、macOS: `libdecotofusoem.dylib`）です。

---

## Table of Contents / 目次

- [Overview / 概要](#overview--概要)
- [Prerequisites / ビルド要件](#prerequisites--ビルド要件)
- [Building & Installation / ビルドとインストール](#building--installation--ビルドとインストール)
- [Testing / テスト (`CTest`)](#testing--テスト-ctest)
- [Using with DecoTofu & Troubleshooting / DecoTofu での利用とトラブルシューティング](#using-with-decotofu--troubleshooting--decotofu-での利用とトラブルシューティング)
- [Architecture & ABI / アーキテクチャと ABI](#architecture--abi--アーキテクチャと-abi)
- [Licenses / ライセンス](#licenses--ライセンス)

---

## Overview / 概要

* **DecoTofu-SOEM (`2.0.0`)** statically links upstream **SOEM 2.0**, re-exports SOEM's `ecx_*` / `ec_*` API alongside 17 C shim functions through a canonical 117-symbol export table ([decotofu/decotofusoem.exports](decotofu/decotofusoem.exports)), and provides an installable C header ([decotofu/decotofusoem.h](decotofu/decotofusoem.h)) and CMake package target (`decotofusoem::decotofusoem`).
* **DecoTofu-SOEM (`2.0.0`)** は **SOEM 2.0** を静的リンクし、117 個の正規シンボル表（[decotofu/decotofusoem.exports](decotofu/decotofusoem.exports)）を通じて SOEM API（100 関数）と 17 個の C シム関数を再エクスポートします。公開ヘッダ（[decotofu/decotofusoem.h](decotofu/decotofusoem.h)）および CMake パッケージ（`decotofusoem::decotofusoem`）としてインストール可能です。
* The 17 C shim functions implement heap-allocated `ecx_contextt` / `ecx_parcelt` management, redundant port access, a cyclic process data thread (`ecatthread`) with SOEM 2.0 cyclic mailbox servicing (`ecx_mbxhandler`), Distributed Clocks (DC) PI drift compensation (`ec_sync`), interruptible monotonic cycle sleep (`ec_timer_sleep`), clean timed thread shutdown (`ec_wait_thread` / `ec_stop`), safe network adapter enumeration (`ec_adapters`), and FFI ABI introspection (`ec_version`, `ec_sizeof_*`, `ec_max_*`).
* 17 個のシム関数により、ヒープ上のコンテキスト／パーセル管理、冗長ポート取得、DC 同期補正（`ec_sync`）＆サイクリックメールボックス処理（`ecx_mbxhandler`）付き周期スレッド、タイムアウト付き安全停止、ネットワークアダプタ列挙、および FFI ABI サイズ検証を提供します。

---

## Prerequisites / ビルド要件

* **CMake**: **3.28** or later ([CMakeLists.txt](CMakeLists.txt); `CMAKE_BUILD_TYPE` defaults to `Release` for single-config generators when unset).
  * **CMake**: **3.28** 以上（シングルコンフィグ生成時は未指定で `Release` になります）。
* **SOEM Source Tree**: Clone or extract [OpenEtherCATsociety/SOEM](https://github.com/OpenEtherCATsociety/SOEM) (2.0) into the `SOEM/` directory at the repository root.
  * **SOEM ソースコード**: [OpenEtherCATsociety/SOEM](https://github.com/OpenEtherCATsociety/SOEM)（2.0）をリポジトリ直下の `SOEM/` ディレクトリに配置してください。
* **Platform Requirements / プラットフォーム別要件**:
  * **Windows (`x64` / `x86`)**: Visual Studio (MSVC / `nmake`) and [Npcap](https://npcap.com/) installed in **WinPcap API-compatible Mode**. Windows **ARM64** is explicitly rejected by [CMakeLists.txt](CMakeLists.txt) because bundled WinPcap/Npcap import libraries are only provided for `x86` and `x64`.
    * **Windows (`x64` / `x86`)**: Visual Studio（MSVC / `nmake`）および **WinPcap API 互換モードでインストールした Npcap** が必要です（同梱 WinPcap/Npcap ライブラリが x86/x64 のみのため ARM64 は非対応です）。
  * **Linux**: GCC or Clang, `make`, `pthread`, and `rt` (build `SOEM` static library with `-DCMAKE_POSITION_INDEPENDENT_CODE=ON`).
    * **Linux**: GCC または Clang、`make`、`pthread`、`rt`（`SOEM` 静的ライブラリは `-DCMAKE_POSITION_INDEPENDENT_CODE=ON` 付きでビルドしてください）。
  * **macOS**: Xcode Command Line Tools (`clang`, `make`), `pthread`, and `pcap` (upstream SOEM 2.0 ships `win32`/`linux`/`rtk` backends; macOS builds require a macOS-enabled SOEM backend; Mach-O `ld` rejects `--version-script`, so defined symbols are exported globally on macOS).
    * **macOS**: Xcode Command Line Tools、`pthread`、`pcap`（macOS 対応の SOEM バックエンドが必要。Mach-O の制約上、全定義シンボルがグローバルエクスポートされます）。

---

## Building & Installation / ビルドとインストール

### Windows (Visual Studio Developer Command Prompt)

Open a **Visual Studio Developer Command Prompt** matching your JDK architecture (`x64` or `x86`) and run:
使用する JDK（64-bit / 32-bit）に合わせた **Visual Studio 開発者コマンドプロンプト** を開き、以下を実行します。

```bat
REM 1. Build SOEM static library (SOEM/build/soem.lib)
cd SOEM
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -G "NMake Makefiles"
nmake

REM 2. Build DecoTofu-SOEM shared library & tests (build/decotofusoem.dll)
cd ..\..
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -G "NMake Makefiles"
nmake
ctest --output-on-failure
```

*(Multi-config Visual Studio generator / Visual Studio マルチコンフィグ利用時: `cmake --build . --config Release` / `ctest -C Release --output-on-failure`)*

### Linux

```bash
# 1. Build SOEM static library with PIC (SOEM/build/libsoem.a)
cd SOEM
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON
make

# 2. Build DecoTofu-SOEM shared library & tests (build/libdecotofusoem.so)
cd ../..
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make
ctest --output-on-failure
```

### CMake Options & Installation / CMake オプションとインストール

* **`SOEM_DIR`** (default: `<repo>/SOEM`): Path to the SOEM source tree. / SOEM ソースツリーへのパス。
* **`SOEM_BUILD_DIR`** (default: `${SOEM_DIR}/build`): Path to the built SOEM static library (`soem.lib` / `libsoem.a`) and generated `ec_options.h`. / ビルド済み SOEM 出力ディレクトリ。
* **`DECOTOFUSOEM_WARNINGS_AS_ERRORS`** (default: `ON`): Treat compiler warnings as errors (`/WX` on MSVC, `-Werror` on GCC/Clang). / 警告をエラーとして扱う設定。
* **Install (`cmake --install build --prefix <dir>`)**: Installs the `decotofusoem` shared/import libraries, [decotofu/decotofusoem.h](decotofu/decotofusoem.h), generated `decotofusoem_version.h`, bundled SOEM headers (`include/decotofusoem/soem/...`), and self-contained CMake config files (`decotofusoem::decotofusoem` via `decotofusoemConfig.cmake` / `decotofusoemConfigVersion.cmake` / `decotofusoemTargets.cmake`).
  * 共有ライブラリ・公開ヘッダ・バージョンヘッダ・同梱 SOEM ヘッダ・`find_package(decotofusoem)` 用 CMake ターゲットを一式インストールします。

---

## Testing / テスト (`CTest`)

CTest executes two native test binaries defined in [CMakeLists.txt](CMakeLists.txt):

| CTest Target / テスト名 | Binary / 実行ファイル | Coverage / 検証内容 |
| :--- | :--- | :--- |
| **`decotofusoem_unit`** | `test_decotofusoem_unit` ([tests/test_decotofusoem_unit.c](tests/test_decotofusoem_unit.c)) | `ec_sync` DC PI drift & windup clamping, cycle step logic, timespec/timer helpers, atomic acquire/release helpers, context/parcel zero-init, and version/ABI introspection<br>DC PI 補正・周期制御・タイマ計算・アトミック操作・コンテキスト初期化・ABI サイズ検証 |
| **`decotofusoem_abi`** | `test_decotofusoem_abi` ([tests/test_decotofusoem_abi.c](tests/test_decotofusoem_abi.c)) | Dynamically loads `decotofusoem` (`LoadLibraryA` / `dlopen`), asserts all **117** symbols in [decotofu/decotofusoem.exports](decotofu/decotofusoem.exports) resolve, verifies `ec_version()` == `"2.0.0"`, and tests `ec_wait_thread` behavior<br>共有ライブラリの動的ロード・全 117 シンボル解決・バージョン文字列・スレッド待機検証 |

---

## Using with DecoTofu & Troubleshooting / DecoTofu での利用とトラブルシューティング

* **Deployment in DecoTofu**: Copy `build/decotofusoem.dll` (or `Release/decotofusoem.dll`, `libdecotofusoem.so`, `libdecotofusoem.dylib`) into DecoTofu's runtime directory (such as `web/plugins/` or `web/`), then load it via **SOEM EtherCAT Monitor** (`Ctrl+Shift+M` → *Connection & Scan*) or JavaScript (`soem.load("web/plugins/decotofusoem.dll")`).
  * **DecoTofu への配置**: ビルドした共有ライブラリを DecoTofu の作業ディレクトリまたは `web/plugins/` 等へ配置し、**SOEM EtherCAT モニタ**（`Ctrl+Shift+M`）または `soem.load(...)` から読み込みます。
* **Adapter Enumeration vs `ecx_config_init()` ("No slaves found")**:
  * Adapter enumeration (`ec_adapters()` / `soem.find_adapters()`) succeeds whenever Npcap/sockets work, even without hardware attached; `ecx_config_init()` fails when no slave answers Ethernet frames on the selected NIC.
  * Check: **(1) Npcap** installed with **WinPcap API-compatible Mode** enabled; **(2) Permissions** (run with sufficient capture privileges — Administrator or Npcap admin-only setting off on Windows; `sudo` or `cap_net_raw,cap_net_admin=eip` on Linux); **(3) Architecture match** (x64 JDK requires x64 `decotofusoem.dll`); **(4) Physical NIC link** (plug straight into Slave 1 IN port without non-transparent L2/L3 routers or switches, avoid Hyper-V/VPN virtual adapters, wait for link-up). DecoTofu's **Probe Adapter** tool in the EtherCAT Monitor automates these checks.
  * **通信開始時のスレーブ未検出チェック**: (1) WinPcap 互換モード有効の Npcap、(2) キャプチャ権限（Windows 権限 / Linux `CAP_NET_RAW`）、(3) x64/x86 の JDK 一致、(4) 物理 NIC のリンクアップ・直結配線を確認してください。

---

## Architecture & ABI / アーキテクチャと ABI

### Canonical Export List (`decotofu/decotofusoem.exports`)

* [decotofu/decotofusoem.exports](decotofu/decotofusoem.exports) is the single source of truth for all **117** symbols exported by `decotofusoem` (**17** C shim functions implemented in [decotofu/decotofusoem.c](decotofu/decotofusoem.c) + **100** SOEM 2.0 `ec_*` / `ecx_*` functions statically linked and re-exported).
  * [decotofu/decotofusoem.exports](decotofu/decotofusoem.exports) は `decotofusoem` がエクスポートする全 **117** シンボル（シム **17** 個＋SOEM 2.0 **100** 関数）の単一定義です。
* DecoTofu resolves these symbols by name via `jnr-ffi` (`SoemLibrary`), and C/C++ callers include [decotofu/decotofusoem.h](decotofu/decotofusoem.h). CMake generates `${CMAKE_BINARY_DIR}/decotofusoem.def` (Windows) and `${CMAKE_BINARY_DIR}/decotofusoem.map` (Linux ELF `--version-script`) directly from `.exports`. Always edit [decotofu/decotofusoem.exports](decotofu/decotofusoem.exports) rather than generated linker scripts.
  * Windows 用 `.def` と Linux 用 `.map` は CMake が自動生成するため、変更時は必ず [decotofu/decotofusoem.exports](decotofu/decotofusoem.exports) を編集してください。

### `ecx_parcelt` ABI Layout

```c
typedef struct ecx_parcel {
  ecx_contextt        *context;
  OSAL_THREAD_HANDLE  *thread;
  int                 *wkc;
  int64               *cycletime;
  boolean             *dorun;
  boolean             *isprocess;
} ecx_parcelt;
```

*(Field order is locked to DecoTofu's `SoemEtherCAT.ecx_parcelt` FFI struct layout; verified at load time alongside `ec_sizeof_*`, `EC_MAXSLAVE`, and `EC_MAXGROUP`.)*

### Shim Functions (`decotofu/decotofusoem.h` / `decotofu/decotofusoem.c`)

| Function / 関数 | Description / 説明 |
| :--- | :--- |
| `ecx_contextt *ec_malloc_context(void)` | Allocates and zero-initializes `ecx_contextt` + `port.redport` via `osal_malloc` (initializes Linux `sockhandle`s to `-1`; rolls back on OOM).<br>`ecx_contextt` と `port.redport` をゼロ初期化して確保します（OOM 時は全解放）。 |
| `void ec_free_context(ecx_contextt *context)` | Frees `context->port.redport` and `context`. Call after `ecx_close(context)` (do not replace `port.redport` externally).<br>`ecx_close(context)` 後に `port.redport` と `context` を解放します。 |
| `ecx_redportt *ec_redport(ecx_contextt *context)` | Returns `context->port.redport` for `ecx_init_redundant()`.<br>冗長ポート構成用の `context->port.redport` を返します。 |
| `ecx_parcelt *ec_malloc_parcel(ecx_contextt *context)` | Allocates zero-initialized `ecx_parcelt` sharing `context`, `thread`, `wkc`, `cycletime`, `dorun`, and `isprocess`.<br>JVM とネイティブスレッド間で共有する `ecx_parcelt` を確保します。 |
| `void ec_free_parcel(ecx_parcelt *parcel)` | Signals `*dorun = FALSE` and waits for any active thread on Windows/POSIX before freeing sub-fields (excluding `context`) and `parcel`; skips freeing if thread exit cannot be confirmed to prevent use-after-free.<br>Windows/POSIX 上で生存スレッドがあれば `*dorun = FALSE` で停止待機した後に各要素と `parcel` を解放します（終了を確認できない場合は UAF 防止のため解放しません）。 |
| `int ec_run(ecx_parcelt *parcel)` | Validates `parcel` pointers, prevents duplicate start, and spawns `ecatthread` (`CreateThread` on Windows; `pthread_create` with page-aligned stack `>= PTHREAD_STACK_MIN` and best-effort RT priority on POSIX). Caller must serialize lifecycle calls per `parcel`.<br>妥当性・二重起動検査後に `ecatthread` 周期スレッドを起動します（呼び出し側で直列化必須）。 |
| `int ec_wait_thread(ecx_parcelt *parcel, int timeoutMillis)` | Waits for `ecatthread` exit (`WaitForSingleObject` on Windows; `pthread_join` / `pthread_tryjoin_np` / `pthread_clockjoin_np` / `pthread_timedjoin_np` on Linux; `pthread_join` for `timeoutMillis < 0` on POSIX/macOS). Returns `1` exited/idle, `0` timeout, `-1` error/unsupported.<br>周期スレッド終了を待機します（終了 `1`・タイムアウト `0`・エラー `-1`）。 |
| `int ec_stop(ecx_parcelt *parcel, int timeoutMillis)` | Stores `*parcel->dorun = FALSE` with release semantics and calls `ec_wait_thread(parcel, timeoutMillis)` (`-1` if `parcel == NULL`).<br>停止要求を書き込み、スレッド終了待機まで一括実行します。 |
| `ec_adaptert *ec_adapters(void)` | Safely enumerates network adapters in system order (`pcap_findalldevs` on Windows, `if_nameindex` on Linux) into `osal_malloc` nodes.<br>利用可能なネットワークアダプタ一覧の連結リストを返します。 |
| `void ec_free_adapters_list(ec_adaptert *list)` | Frees the adapter list returned by `ec_adapters()`.<br>`ec_adapters()` が返したリストを解放します。 |
| `const char *ec_version(void)` | Returns `DECOTOFUSOEM_VERSION_STRING` (`"2.0.0"`).<br>ライブラリバージョン文字列（`"2.0.0"`）を返します。 |
| `size_t ec_sizeof_context(void)` | Returns `sizeof(ecx_contextt)` for FFI ABI verification.<br>`ecx_contextt` のバイトサイズを返します。 |
| `size_t ec_sizeof_parcel(void)` | Returns `sizeof(ecx_parcelt)` for FFI ABI verification.<br>`ecx_parcelt` のバイトサイズを返します。 |
| `size_t ec_sizeof_slave(void)` | Returns `sizeof(ec_slavet)` for FFI ABI verification.<br>`ec_slavet` のバイトサイズを返します。 |
| `size_t ec_sizeof_group(void)` | Returns `sizeof(ec_groupt)` for FFI ABI verification.<br>`ec_groupt` のバイトサイズを返します。 |
| `int ec_max_slave(void)` | Returns compiled `EC_MAXSLAVE` constant.<br>ビルド時の `EC_MAXSLAVE` を返します。 |
| `int ec_max_group(void)` | Returns compiled `EC_MAXGROUP` constant.<br>ビルド時の `EC_MAXGROUP` を返します。 |

### Cyclic Thread & Distributed Clocks (`ecatthread` & `ec_sync`)

* **Cyclic Mailbox Handling (`ecx_mbxhandler`)**: After receiving process data (`last_wkc > 0`) when group 0 cyclic mailbox mapping (`mbxstatus`, `mbxtxqueue.mbxmutex`, `mbxpool.mbxmutex`) is active, `ecatthread` services up to `4` (`ECAT_MBX_HANDLER_LIMIT`) cyclic mailbox operations per cycle before sleeping.
  * **サイクリックメールボックス処理**: `last_wkc > 0` かつグループ 0 のサイクリックメールボックス構成時、スリープ前に 1 周期あたり最大 `4` 件の `ecx_mbxhandler` 処理を行います。
* **PI Drift Compensation (`ec_sync`)**: When Distributed Clocks are active (`slavelist[0].hasdc` via `ecx_configdc()`) and `last_wkc > 0`, `ec_sync` computes phase error against `EC_SYNC_REF_NSEC` (`50,000 ns`) with overflow-free modulo arithmetic (`EC_SYNC_ERROR_SCALE = 100`, `EC_SYNC_INTEGRATOR_DIV = 20`) and clamps integrator/offset output within `[-cycletime / 2, +cycletime / 2]`; when `last_wkc <= 0`, `toff` resets to `0` so frame loss never latches a stale offset.
  * **PI ドリフト補正 (`ec_sync`)**: DC 有効かつ `last_wkc > 0` 時、`EC_SYNC_REF_NSEC` (`50,000 ns`) 基準で位相補正量を算出し `[-cycletime / 2, +cycletime / 2]` にクランプします（通信断時は `toff = 0` リセット）。
* **High-Resolution Interruptible Sleep (`ec_timer_sleep`)**: Maintains an absolute monotonic deadline (`clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, ...)` on Linux; `osal_get_monotonic_time()` + `osal_monotonic_sleep()` on Windows), resyncing cleanly after overruns without catch-up frame bursts. Normal cycles (`<= 50 ms`) wake directly at `deadline`; long intervals sleep in `50 ms` slices checking `*dorun` via acquire loads for prompt stop.
  * **高精度中断可能スリープ**: Linux/Windows ともに絶対モノトニック時刻で周期を維持し、50 ms 超の長周期時は 50 ms スライスで `*dorun` を監視して即時停止可能にしています。
* **Clean Exit**: `ecatthread` checks `*dorun` before send, after receive, and after sleep so `*dorun = FALSE` exits cleanly without emitting orphaned frames.
  * **クリーン終了**: 送信前・受信後・スリープ後に `*dorun` を検査し、停止時に未回収フレームを送信しません。

---

## Licenses / ライセンス

* **DecoTofu-SOEM Wrapper (`decotofu/`, `cmake/`, `tests/`)**: All rights and copyright to the DecoTofu-SOEM wrapper code are reserved by the author (`mizoguch-ken`).
  * **DecoTofu-SOEM ラッパコード**: 著作権は作者（`mizoguch-ken`）に留保されます。
* **SOEM (`SOEM/`, [SOEM/LICENSE.md](SOEM/LICENSE.md))**: Dual-licensed under **GPL-3.0** or a **Commercial License** (RT-Labs AB / Arthur Ketels / Speciaal Machinefabriek Ketels v.o.f.). Building or operating an EtherCAT network master also requires an EtherCAT Master License from Beckhoff Automation GmbH where applicable.
  * **SOEM 本体 ([SOEM/LICENSE.md](SOEM/LICENSE.md))**: **GPL-3.0** または **商用ライセンス** のデュアルライセンスです（EtherCAT マスタ運用時の Beckhoff EtherCAT マスタライセンス要件にご注意ください）。
