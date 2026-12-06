"""
//lastEdit=>2026.12.06-14:57
//lastEdit=>2026.12.05-18:24
//lastEdit=>2026.12.04-21:20
//lastEdit=>2026.11.25-22:28
creat:2026.04.16
aut: vgtxc
ver: src#20260428
ver: 20261102
ver: 20261106
ver: 20261206
"""
import os
import sys
import re
import time
import shutil
import subprocess
from rich import print


# ================= 辅助函数统一封装(_func_aux) =================
class _FuncAux:
    """低级辅助函数统一封装: 字符串/列表/路径/类型判断/文件读写/目录/配置块/系统调用。使用方式: _func_aux.xxx()"""

    # ---------- 日志 ----------
    @staticmethod
    def log_info(msg):
        print(f"[green]{msg}[/green]")

    @staticmethod
    def log_warn(msg):
        print(f"[blue]{msg}[/blue]")

    @staticmethod
    def log_erro(msg):
        print(f"[red]{msg}[/red]")

    # ---------- 类型判断 ----------
    @staticmethod
    def is_str(value) -> bool:
        return isinstance(value, str)

    @staticmethod
    def is_list(value) -> bool:
        return isinstance(value, list)

    @staticmethod
    def is_tuple(value) -> bool:
        return isinstance(value, tuple)

    @staticmethod
    def is_dict(value) -> bool:
        return isinstance(value, dict)

    @staticmethod
    def is_bool_text(value: str) -> bool:
        return value in ("True", "False")

    @staticmethod
    def to_bool(value: str) -> bool:
        return value == "True"

    # ---------- 字符串处理 ----------
    @staticmethod
    def strip(text: str) -> str:
        return text.strip()

    @staticmethod
    def replace(text: str, old: str, new: str) -> str:
        return text.replace(old, new)

    @staticmethod
    def split_lines(text: str) -> list:
        return text.split("\n")

    @staticmethod
    def join_lines(lines: list) -> str:
        return "\n".join(lines)

    @staticmethod
    def remove_comment(text: str) -> str:
        # vpkg.cnf规范: 只允许“#”单行注释; 此处兼容去除行尾注释
        return re.sub(r"#.*$", "", text, flags=re.MULTILINE)

    @staticmethod
    def nonempty_lines(text: str) -> list:
        return [ln for ln in _func_aux.split_lines(text) if ln.strip()]

    @staticmethod
    def partition(text: str, sep: str) -> tuple:
        return text.partition(sep)

    @staticmethod
    def startswith(text: str, prefix: str) -> bool:
        return text.startswith(prefix)

    @staticmethod
    def endswith(text: str, suffix) -> bool:
        return text.endswith(suffix)

    @staticmethod
    def parse_kv_args(args: list) -> dict:
        # 解析 conf 命令参数: key=value
        result = {}
        for item in args:
            if "=" not in item:
                _func_aux.log_erro(f"erro->conf argument must be key=value...>{item}<")
                continue
            k, _, v = item.partition("=")
            k, v = k.strip(), v.strip()
            if not k:
                _func_aux.log_erro(f"erro->conf argument key empty...>{item}<")
                continue
            result[k] = v
        return result

    # ---------- 列表处理 ----------
    @staticmethod
    def list_append(target: list, value):
        target.append(value)
        return target

    @staticmethod
    def list_extend(target: list, values):
        target.extend(values)
        return target

    @staticmethod
    def list_contains(target: list, value) -> bool:
        return value in target

    @staticmethod
    def list_differ(listA: list, listB: list) -> list:
        return [item for item in listB if item not in listA]

    @staticmethod
    def first_or_empty(args: list, default_value):
        return args[0] if args else default_value

    # ---------- 路径处理 ----------
    @staticmethod
    def path_norm(path: str) -> str:
        return path.replace("\\", "/")

    @staticmethod
    def path_join(*parts) -> str:
        return _func_aux.path_norm(os.path.join(*parts))

    @staticmethod
    def path_dir(path: str) -> str:
        return _func_aux.path_norm(os.path.dirname(path))

    @staticmethod
    def path_base(path: str) -> str:
        return os.path.basename(path)

    @staticmethod
    def path_split(path: str) -> tuple:
        return os.path.split(path)

    @staticmethod
    def path_abs(path: str) -> str:
        return _func_aux.path_norm(os.path.abspath(path))

    @staticmethod
    def exists(path: str) -> bool:
        return os.path.exists(path)

    @staticmethod
    def is_file(path: str) -> bool:
        return os.path.isfile(path)

    @staticmethod
    def is_dir(path: str) -> bool:
        return os.path.isdir(path)

    # ---------- 目录处理 ----------
    @staticmethod
    def mkdir(path: str):
        if not os.path.exists(path):
            os.mkdir(path)
            _func_aux.log_warn(f"info->creat dir...>{path}<")

    @staticmethod
    def makedirs(path: str):
        os.makedirs(path, exist_ok=True)

    @staticmethod
    def clean_dir(aim_path: str) -> str:
        if not os.path.exists(aim_path):
            _func_aux.log_warn(f"warn->not exists the dir...>{aim_path}<")
            return vpkg_retvalu
        shutil.rmtree(aim_path)
        os.mkdir(aim_path)
        _func_aux.log_warn(f"warn->clean the dir...>{aim_path}<")
        return vpkg_retvalu

    @staticmethod
    def scandir_files_dirs(aim_path: str) -> tuple:
        file_list, dir_list = [], []
        for idx in os.scandir(aim_path):
            if idx.is_file():
                file_list.append(idx.path)
            if idx.is_dir():
                dir_list.append(idx.path)
        return (file_list, dir_list)

    @staticmethod
    def get_stop_dir(aim_path: str) -> str:
        # 解压后寻找停止目录: 当前目录只有一个子项且为目录时继续深入
        current = aim_path
        while True:
            entries = [e for e in os.listdir(current) if not e.startswith(".")]
            subdirs = [e for e in entries if os.path.isdir(os.path.join(current, e))]
            if len(entries) != 1 or len(subdirs) != 1:
                return current
            current = os.path.join(current, subdirs[0])

    # ---------- 时间戳(备份目录命名) ----------
    @staticmethod
    def timestamp() -> str:
        return time.strftime("%Y%m%d_%H%M%S")

    # ---------- 假删除目录: 重命名备份后重建空目录 ----------
    @staticmethod
    def fake_delete_dir(aim_path: str, suffix: str = "") -> str:
        if not os.path.exists(aim_path):
            _func_aux.log_warn(f"warn->not exists the dir...>{aim_path}<")
            os.makedirs(aim_path, exist_ok=True)
            return vpkg_retvalu
        if not suffix:
            suffix = _func_aux.timestamp()
        bak_path = f"{aim_path}_bak_{suffix}"
        # 同一秒内重复执行时避免重名冲突
        idx = 1
        while os.path.exists(bak_path):
            bak_path = f"{aim_path}_bak_{suffix}_{idx}"
            idx += 1
        os.rename(aim_path, bak_path)
        os.makedirs(aim_path, exist_ok=True)
        _func_aux.log_warn(f"warn->fake delete dir...>{aim_path}<...backup to...>{bak_path}<")
        return vpkg_retvalu

    # ---------- 文件新建修改删除 ----------
    @staticmethod
    def read_text(path: str, default: str = "") -> str:
        if not os.path.exists(path):
            return default
        with open(path, "r", encoding="utf8") as f:
            return f.read()

    @staticmethod
    def write_text(path: str, content: str):
        father = os.path.dirname(path)
        if father and not os.path.exists(father):
            os.makedirs(father, exist_ok=True)
        with open(path, "w", encoding="utf8", newline="\n") as f:
            f.write(content)

    @staticmethod
    def append_text(path: str, content: str):
        father = os.path.dirname(path)
        if father and not os.path.exists(father):
            os.makedirs(father, exist_ok=True)
        with open(path, "a", encoding="utf8", newline="\n") as f:
            f.write(content)

    @staticmethod
    def remove_file(path: str):
        if os.path.exists(path):
            os.remove(path)

    @staticmethod
    def remove_tree(path: str):
        if os.path.exists(path):
            shutil.rmtree(path)

    @staticmethod
    def copy_file(src: str, dst: str):
        shutil.copy2(src, dst)

    @staticmethod
    def copy_tree(src: str, dst: str):
        shutil.copytree(src, dst, dirs_exist_ok=True)

    @staticmethod
    def rename(src: str, dst: str):
        os.rename(src, dst)

    # ---------- 跨条目引用解析(readme: item_type=[info,tool,script]) ----------
    @staticmethod
    def resolve_cross_ref(text: str) -> tuple:
        """
        解析跨条目引用 <item_type.item_name.keyword>, 返回 (解析后文本, 是否全部成功):
            item_type : info   -> vpkg_info   (软件自身信息, item_name建议写vpkg, 实际忽略)
                        tool   -> vpkg_tool   (工具条目)
                        script -> vpkg_script (脚本条目)
            item_name : 选定类型下属的条目名
            keyword   : platform/name/version/local_path/symbol_excu
        规则:
            1.只允许向前引用: 引用值取自已完成自引用解包的前序条目;
            2.引用失败(条目缺失/关键字非法/值为空)时输出错误信息并停止解析,
              返回 ok=False, 由调用方将相应对象从字典中删除;
              script对象解引用失败则停止创建该脚本;
            3.多轮迭代解析支持链式引用, 上限5轮防循环引用死循环。
        """
        pattern = re.compile(r"<(info|tool|script)\.([^.<>\s]+)\.([a-zA-Z_][a-zA-Z0-9_]*)>")
        allow_kw = ("platform", "name", "version", "local_path", "symbol_excu")
        repo_map = {"info": vpkg_info, "tool": vpkg_tool, "script": vpkg_script}

        def _lookup(item_type: str, item_name: str, keyword: str):
            if keyword not in allow_kw:
                _func_aux.log_erro(f"erro->cross ref unsupported keyword...>{item_type}.{item_name}.{keyword}<")
                return None
            repo = repo_map[item_type]
            node = repo if item_type == "info" else repo.get(item_name)
            if node is None:
                _func_aux.log_erro(f"erro->cross ref item not found...>{item_type}.{item_name}<")
                return None
            value = node.get(keyword)
            if value is None or value == "":
                _func_aux.log_erro(f"erro->cross ref keyword empty...>{item_type}.{item_name}.{keyword}<")
                return None
            return str(value)

        for _ in range(5):
            failed = False
            changed = False

            def _sub(m):
                nonlocal failed, changed
                if failed:
                    return m.group(0)
                val = _lookup(m.group(1), m.group(2), m.group(3))
                if val is None:
                    failed = True          # 引用失败: 停止解析
                    return m.group(0)
                changed = True
                return val

            new_text = pattern.sub(_sub, text)
            if failed:
                return (text, False)
            if new_text != text:
                text = new_text
            if not changed:
                break
        # 迭代上限后仍残留合法引用格式 -> 视为循环引用, 判定失败
        if pattern.search(text):
            _func_aux.log_erro("erro->cross ref circular or unresolved reference!!!")
            return (text, False)
        return (text, True)

    # ---------- 提取文本中跨条目引用的tool依赖名单 ----------
    @staticmethod
    def extract_tool_refs(text: str) -> list:
        pattern = re.compile(r"<tool\.([^.<>\s]+)\.[a-zA-Z_][a-zA-Z0-9_]*>")
        deps = []
        for m in pattern.finditer(text):
            name = m.group(1)
            if name not in deps:
                deps.append(name)
        return deps

    # ---------- 判断脚本依赖的tool是否全部已安装 ----------
    @staticmethod
    def script_deps_installed(script_name: str) -> bool:
        for dep in vpkg_script_deps.get(script_name, []):
            tool = vpkg_tool.get(dep)
            if tool is None or not tool.get("install_statu", False):
                return False
        return True

    # ---------- 配置块处理 ----------
    @staticmethod
    def extract_config_block(text: str, head_symbol: str, tail_symbol: str) -> str:
        # 从配置文本中提取完整块(含头尾符号), 不存在返回空串
        lines = _func_aux.split_lines(text)
        begin, end = -1, -1
        for i, ln in enumerate(lines):
            if ln.strip() == head_symbol:
                begin = i
                continue
            if begin >= 0 and ln.strip() == tail_symbol:
                end = i
                break
        if begin >= 0 and end >= begin:
            return _func_aux.join_lines(lines[begin:end + 1]) + "\n"
        return ""

    @staticmethod
    def replace_config_block(text: str, head_symbol: str, tail_symbol: str, new_block: str) -> str:
        # 替换配置文本中的指定块; 若不存在则追加到末尾
        lines = _func_aux.split_lines(text)
        begin, end = -1, -1
        for i, ln in enumerate(lines):
            if ln.strip() == head_symbol:
                begin = i
                continue
            if begin >= 0 and ln.strip() == tail_symbol:
                end = i
                break
        new_block = new_block.rstrip("\n")
        if begin >= 0 and end >= begin:
            new_lines = lines[:begin] + _func_aux.split_lines(new_block) + lines[end + 1:]
            return _func_aux.join_lines(new_lines).rstrip("\n") + "\n"
        base = text.rstrip("\n")
        if base:
            return base + "\n\n" + new_block + "\n"
        return new_block + "\n"

    # ---------- 系统调用 ----------
    @staticmethod
    def system_run_cmd(cmd) -> bool:
        result = subprocess.run(cmd)
        if result.returncode != 0:
            _func_aux.log_erro(f"erro->_system_run_cmd...{cmd}")
        return result.returncode == 0

    @staticmethod
    def run_cmd(cmd) -> subprocess.CompletedProcess:
        return subprocess.run(cmd)


_func_aux = _FuncAux()


# ================= 颜色与日志打印封装 =================
def log_info(msg):
    _func_aux.log_info(msg)


def log_warn(msg):
    _func_aux.log_warn(msg)


def log_erro(msg):
    _func_aux.log_erro(msg)


# ================= 软件全局变量 =================
vpkg_root = str()                   # 01路径,软件二进制或脚本文件所在的文件夹
vpkg_root_system = str()            # 01路径,平台系统
vpkg_root_tool = str()              # 01路径,工具路径
vpkg_root_script = str()            # 01路径,脚本文件
vpkg_root_cache = str()             # 01路径,临时文件
vpkg_root_extra = str()             # 01路径,压缩包解压
vpkg_conf_path = str()              # 01路径,配置文件路径
vpkg_conf_symbol = list()           # 02配置文件中的关键词
vpkg_info = dict()                  # 03信息字典
vpkg_infoFmt = dict()               # 03信息字典,格式
vpkg_info_kwOrder = list()          # 03信息字典,自引用解包顺序
vpkg_tool = dict()                  # 03工具字典
vpkg_toolFmt = dict()               # 03工具字典,元素格式
vpkg_tool_kwOrder = list()          # 03工具字典,自引用解包顺序
vpkg_script = dict()                # 04脚本字典
vpkg_scriptFmt = dict()             # 04脚本字典,元素格式
vpkg_script_kwOrder = list()        # 04脚本字典,自引用解包顺序
vpkg_retvalu = "ugv_retvalu"        # 05默认无意义返回值
vpkg_cmd = list()                   # 05默认支持的命令
vpkg_zip_ext = dict()               # 05压缩包后缀名
vpkg_tool_basic = list()            # 05基础软件环境
vpkg_download_proxy = dict()        # 05下载代理, 采用xget代理: https://github.com/xixu-me/xget
vpkg_conf = str()                   # 05配置文件解析出的配置
vpkg_script_deps = dict()           # 05脚本跨条目依赖表: script_name -> [tool_name, ...]

# ================= 05软件内置默认配置 =================
vpkg_conf_default = r"""
# lastEdit=>2026.12.06-18:00
# creat:2026.02.01
# vpkg基本配置
info->vpkg
    platform: x64-win
    name: vpkg
    version: v.xxx
    website: https://github.com/vgtxc/vpkg
    autor: vgtxc
    publish: None
    description: A lightWight sftw manager!!!
    switch_proxy: False
    switch_downTool: wget
over->vpkg
# 基础软件: a7z
info->tool
    platform: x64-win
    name: a7z
    version: v26.04
    website: https://www.7-zip.org/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/7za.exe
    init->install
        <local_path>=https://github.com/ip7z/7zip/releases/download/26.04/7z2604-extra.7z
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 基础软件: aria2
info->tool
    platform: x64-win
    name: aria2
    version: v1.37.0
    website: https://github.com/aria2/aria2
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/aria2c.exe
    init->install
        <local_path>=https://github.com/aria2/aria2/releases/latest/download/aria2-1.37.0-win-64bit-build1.zip
    over->install
    init->env_arg
        aria2_home=<local_path>
        path=<local_path>
    over->env_arg
over->tool
# 下载软件: wget
info->tool
    platform: x64-win
    name: wget
    version: v1.25.0
    website: https://eternallybored.org/misc/wget/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/wget.exe
    init->install
        <local_path>=https://eternallybored.org/misc/wget/releases/wget-1.25.0-win64.zip
    over->install
    init->env_arg
        wget_home=<local_path>
        path=<local_path>
    over->env_arg
over->tool
# 截图软件: fastCapture
info->tool
    platform: x64-win
    name: fastCapture
    version: v11.3
    website: https://www.faststone.org/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/FSCapture.exe
    init->install
        <local_path>=https://www.faststonesoft.net/DN/FSCapture113.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 文本软件: sublime
info->tool
    platform: x64-win
    name: sublime
    version: v4215
    website: https://www.sublimetext.com/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/sublime.exe
    init->install
        <local_path>=https://www.sublimetext.com/download_thanks?target=win-x64-portable#direct-downloads
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 图像高分辨修复
info->tool
    platform: x64-win
    name: ncnn_vulkan
    version: v20250915
    website: https://github.com/BtbN/FFmpeg-Builds
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/waifu2x-ncnn-vulkan.exe
    init->install
        <local_path>=https://github.com/nihui/waifu2x-ncnn-vulkan/releases/download/20250915/waifu2x-ncnn-vulkan-20250915-windows.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 音频处理
info->tool
    platform: x64-win
    name: ffmpeg
    version: v.last
    website: https://github.com/BtbN/FFmpeg-Builds
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/ffmpeg.exe
    init->install
        <local_path>=https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 代码管理
info->tool
    platform: x64-win
    name: git
    version: v2.55.0
    website: https://git-scm.com/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/git.exe
    init->install
        <local_path>=https://github.com/git-for-windows/git/releases/download/v2.55.0.windows.5/PortableGit-2.55.0.5-64-bit.7z.exe
    over->install
    init->env_arg
        path=<local_path>
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 包管理
info->tool
    platform: x64-win
    name: pixi
    version: v.last
    website: https://github.com/prefix-dev/pixi
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/pixi.exe
    init->install
        <local_path>=https://github.com/prefix-dev/pixi/releases/latest/download/pixi-x86_64-pc-windows-msvc.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 脚本: prefix脚本
info->script
    platform: x64-win
    name: prefix
    version: v1.0
    website: void
    local_path: {vpkg_script}/prefix.bat
    init->content
        @echo off
        call <tool.pixi.symbol_excu> shell --manifest-path <tool.pixi.local_path>/pixi.toml
    over->content
over->script
# 工具软件: 编译
info->tool
    platform: x64-win
    name: cmake
    version: v4.5.0-rc1
    website: https://github.com/Kitware/CMake
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/cmake.exe
    init->install
        <local_path>=https://github.com/Kitware/CMake/releases/download/v4.5.0-rc1/cmake-4.5.0-rc1-windows-x86_64.zip
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译
info->tool
    platform: x64-win
    name: xmake
    version: v3.1.1
    website: https://github.com/xmake-io/xmake
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/xmake.exe
    init->install
        <local_path>=https://github.com/xmake-io/xmake/releases/download/v3.1.1/xmake-v3.1.1.win64.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 包管理
info->tool
    platform: x64-win
    name: vcpkg
    version: v20261016
    website: https://github.com/microsoft/vcpkg
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/vcpkg.exe
    init->install
        <local_path>=https://github.com/microsoft/vcpkg/archive/refs/tags/2026.10.16.zip
        <local_path>=https://github.com/microsoft/vcpkg-tool/releases/download/2026-09-26/vcpkg.exe
    over->install
    init->env_arg
        path=<local_path>
        vcpkg_root=<local_path>
        vcpkg_default_triplet=x64-mingw-static
        vcpkg_default_host_triplet=x64-mingw-static
        X_VCPKG_ASSET_SOURCES=x-azurl,https://mirrors.tuna.tsinghua.edu.cn/vcpkg/assets/
        VCPKG_BINARY_SOURCES=clear;x-https,https://mirrors.tuna.tsinghua.edu.cn/vcpkg-ce/cache/,readwrite
    over->env_arg
over->tool
# 工具软件: 编译器, nodejs
info->tool
    platform: x64-win
    name: nodejs
    version: v26.8.2
    website: https://nodejs.org
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/node.exe
    init->install
        <local_path>=https://nodejs.org/dist/v26.8.2/node-v26.8.2-win-x64.zip
    over->install
    init->env_arg
        path=<local_path>
        path=<local_path>/node_modules
        path=<local_path>/node_pkg
        npm_config_prefix=<local_path>/npm_pkg
        npm_config_cache=<local_path>/npm_cache
    over->env_arg
over->tool
# 工具软件: 编译器, python
info->tool
    platform: x64-win
    name: python
    version: v3.15.2
    website: https://www.python.org
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/python.exe
    init->install
        <local_path>=https://www.python.org/ftp/python/3.15.2/python-3.15.2-embed-amd64.zip
        <local_path>=https://bootstrap.pypa.io/get-pip.py
    over->install
    init->env_arg
        path=<local_path>
        path=<local_path>/Scripts
    over->env_arg
over->tool
# 工具软件: 编译器, rust
info->tool
    platform: x64-win
    name: rust
    version: v1.98.1
    website: https://rust-lang.org/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/rustup-init.exe
    init->install
        <local_path>=https://static.rust-lang.org/rustup/dist/x86_64-pc-windows-msvc/rustup-init.exe
    over->install
    init->env_arg
        rustup_home=<local_path>/rustup_home
        cargo_home=<local_path>/cargo_home
        path=<local_path>
        path=<local_path>/cargo_home/bin
        path=<local_path>/rustup_home
    over->env_arg
over->tool
# 工具软件: 编译器, java
info->tool
    platform: x64-win
    name: java
    version: v27
    website: https://www.java.com
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/java.exe
    init->install
        <local_path>=https://download.oracle.com/java/27/latest/jdk-27_windows-x64_bin.zip
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, golang
info->tool
    platform: x64-win
    name: golang
    version: v1.27.3
    website: https://golang.google.cn/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/go.exe
    init->install
        <local_path>=https://go.dev/dl/go1.27.3.windows-amd64.zip
    over->install
    init->env_arg
        go_root=<local_path>
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 编译器, zig
info->tool
    platform: x64-win
    name: zig
    version: v0.17.1
    website: https://ziglang.org/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/zig.exe
    init->install
        <local_path>=https://ziglang.com.cn/download/0.17.1/zig-x86_64-windows-0.17.1.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 编译器, vlang
info->tool
    platform: x64-win
    name: vlang
    version: v0.5
    website: https://vlang.io/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/v.exe
    init->install
        <local_path>=https://github.com/vlang/v/releases/latest/download/v_windows.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 编译器, lua
info->tool
    platform: x64-win
    name: lua
    version: v5.5.0
    website: https://www.lua.org/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/lua55.exe
    init->install
        <local_path>=https://xget.xi-xu.me/sf/projects/luabinaries/files/5.5.0/Tools%20Executables/lua-5.5.0_Win64_bin.zip
        <local_path>=https://xget.xi-xu.me/sf/projects/luabinaries/files/5.5.0/Windows%20Libraries/Static/lua-5.5.0_Win64_mingw6_lib.zip
        <local_path>=https://luarocks.github.io/luarocks/releases/luarocks-3.13.0-windows-64.zip
    over->install
    init->env_arg
        luarocks_config=<local_path>/config.lua
        path=<local_path>
    over->env_arg
over->tool
# 脚本: luarocks配置
info->script
    platform: x64-win
    name: luarocks_config
    version: v1.0
    website: void
    local_path: <tool.lua.local_path>/config.lua
    init->content
        lua_version = "5.5.0"
        -- 1. 定义包的安装目录
        rocks_trees = {
            { name = "user", root = "<tool.lua.local_path>" },
        }
        -- 2. 定义环境路径
        variables = {
            -- Lua 解释器可执行文件全路径
            LUA = "<tool.lua.local_path>/lua55.exe",
            -- Lua 所在目录
            LUA_DIR = "<tool.lua.local_path>",
            -- 可执行文件目录
            LUA_BINDIR = "<tool.lua.local_path>",
            -- 头文件目录 (编译 luasocket 等库时必需)
            LUA_INCDIR = "<tool.lua.local_path>/include",
            -- 库文件目录
            LUA_LIBDIR = "<tool.lua.local_path>",
            -- 编译器设置 (Windows 下通常需要 MinGW 或 MSVC)
            -- 如果使用 MinGW，可能需要指定以下变量：
            -- CC = "x86_64-w64-mingw32-gcc",
            -- LD = "x86_64-w64-mingw32-gcc",
        }
        -- 3. 运行时库设置 (视具体编译环境而定)
        -- MSVCRT = "MSVCRT"
    over->content
over->script
# 工具软件: 编译器, lua_onePro
info->tool
    platform: x64-win
    name: lua_onePro
    version: v5.5.1.0
    website: https://github.com/OneLuaPro/OneLuaPro
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/lua.exe
    init->install
        <local_path>=https://github.com/OneLuaPro/OneLuaPro/releases/download/v5.5.1.0/OneLuaPro-5.5.1.0-x64.zip
        <local_path>/src_code=https://github.com/OneLuaPro/OneLuaPro/archive/refs/tags/v5.5.1.0.zip
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, mingw_w64
info->tool
    platform: x64-win
    name: mingw_w64
    version: v16.2.0
    website: https://github.com/niXman/mingw-builds-binaries
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/gcc.exe
    init->install
        <local_path>=https://github.com/niXman/mingw-builds-binaries/releases/download/16.2.0-rt_v14-rev1/x86_64-16.2.0-release-posix-seh-ucrt-rt_v14-rev1.7z
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, msvc_kit
info->tool
    platform: x64-win
    name: msvc_kit
    version: v.last
    website: https://github.com/loonghao/msvc-kit
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/msvc-kit-x86_64-windows.exe
    init->install
        <local_path>=https://github.com/loonghao/msvc-kit/releases/latest/download/msvc-kit-x86_64-windows.exe
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 编译器, msvc_delphier
info->tool
    platform: x64-win
    name: msvc_delphier
    version: v.last
    website: https://github.com/Delphier/MSVC
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/setup_x64.bat
    init->install
        <local_path>=https://github.com/Delphier/MSVC/releases/download/v14.51.36231/MSVC-14.51.36231.7z
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 编译器, msvc_chnlm
info->tool
    platform: x64-win
    name: msvc_chnlm
    version: v14.51.36260
    website: https://github.com/Delphier/MSVC
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/setup_x64.bat
    init->install
        <local_path>=https://github.com/CHNLM/PortableMSVC-GUI/releases/download/msvc-14.51.36260/PortableMSVC-14.51.36231.7z
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 编译器, w64devkit
info->tool
    platform: x64-win
    name: w64devkit
    version: v2.11.0
    website: https://github.com/skeeto/w64devkit
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/gcc.exe
    init->install
        <local_path>=https://github.com/skeeto/w64devkit/releases/download/v2.11.0/w64devkit-x64-2.11.0.7z.exe
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, mingw-lite
info->tool
    platform: x64-win
    name: mingw-lite
    version: v2.11.0
    website: https://github.com/redpanda-cpp/mingw-lite
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/gcc.exe
    init->install
        <local_path>=https://github.com/redpanda-cpp/mingw-lite/releases/download/next-17-20261101-r0/mingw64-ucrt-next-17-20261101-r0.7z
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, llvm_mingw
info->tool
    platform: x64-win
    name: llvm_mingw
    version: v20260908
    website: https://github.com/mstorsjo/llvm-mingw
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/gcc.exe
    init->install
        <local_path>=https://github.com/mstorsjo/llvm-mingw/releases/download/20260908/llvm-mingw-20260908-ucrt-x86_64.zip
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, llvm_msvc
info->tool
    platform: x64-win
    name: llvm_msvc
    version: v777.3.1
    website: https://github.com/aftermathlabs/llvm-msvc
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/clang-cl.exe
    init->install
        <local_path>=https://github.com/aftermathlabs/llvm-msvc/releases/download/llvm-msvc-v777.3.1/windows-wrapper-llvm-msvc-PDB.zip.001
        <local_path>=https://github.com/aftermathlabs/llvm-msvc/releases/download/llvm-msvc-v777.3.1/windows-wrapper-llvm-msvc-PDB.zip.002
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, llvm_winlibs
info->tool
    platform: x64-win
    name: llvm_winlibs
    version: v16.2.0
    website: https://github.com/brechtsanders/winlibs_mingw
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/gcc.exe
    init->install
        <local_path>=https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-llvm-23.1.3-mingw-w64ucrt-14.0.0-r3.7z
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, mingw_winlibs
info->tool
    platform: x64-win
    name: mingw_winlibs
    version: v16.2.0
    website: https://github.com/brechtsanders/winlibs_mingw
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/gcc.exe
    init->install
        <local_path>=https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-mingw-w64ucrt-14.0.0-r3.7z
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, llvm_qt
info->tool
    platform: x64-win
    name: llvm_qt
    version: v6.11.2
    website: https://github.com/yuanpeirong/buildQt
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/qmake.exe
    init->install
        <local_path>=https://github.com/yuanpeirong/buildQt/releases/download/Qt6.11.2_rev0/Qt_6.11.2-static-Release_llvm-mingw22.1.8_64_UCRT.7z
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, mingw_qt
info->tool
    platform: x64-win
    name: mingw_qt
    version: v6.11.2
    website: https://github.com/yuanpeirong/buildQt
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/qmake.exe
    init->install
        <local_path>=https://github.com/yuanpeirong/buildQt/releases/download/Qt6.11.2_rev0/Qt_6.11.2-static-Release_mingw1620_64_UCRT.7z
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 编译器, msvc_qt
info->tool
    platform: x64-win
    name: msvc_qt
    version: v6.11.2
    website: https://github.com/yuanpeirong/buildQt
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/bin/qmake.exe
    init->install
        <local_path>=https://github.com/yuanpeirong/buildQt/releases/download/Qt6.11.2_rev0/Qt_6.11.2-static-Release_msvc2026_64.7z
    over->install
    init->env_arg
        path=<local_path>/bin
    over->env_arg
over->tool
# 工具软件: 下载软件, motrix
info->tool
    platform: x64-win
    name: motrix
    version: v2.2.1
    website: https://motrix.app/zh/
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/Motrix.exe
    init->install
        <local_path>=https://dl.motrix.app/releases/Motrix-2.2.1-win.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 代理工具, Hiddify
info->tool
    platform: x64-win
    name: Hiddify
    version: v.last
    website: https://github.com/hiddify/hiddify-app
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/Hiddify.exe
    init->install
        <local_path>=https://github.com/hiddify/hiddify-app/releases/lastest/download/Hiddify-Windows-Portable-x64.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 代理工具, FlClash
info->tool
    platform: x64-win
    name: FlClash
    version: v0.9.2
    website: https://github.com/chen08209/FlClash
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/FlClash.exe
    init->install
        <local_path>=https://github.com/chen08209/FlClash/releases/download/v0.9.2/FlClash-0.9.2-windows-amd64.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 代理工具, v2rayN
info->tool
    platform: x64-win
    name: v2rayN
    version: v7.25.6
    website: https://github.com/2dust/v2rayN
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/v2rayN.exe
    init->install
        <local_path>=https://github.com/2dust/v2rayN/releases/download/7.25.6/v2rayN-windows-64.zip
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 工具软件: 反编译工具, cheat_engine
info->tool
    platform: x64-win
    name: cheat_engine
    version: v7.7.0
    website: https://www.cheatengine.org
    local_path: {vpkg_tool}/<name>/<version>
    symbol_excu: <local_path>/cheatEngine.exe
    init->install
        <local_path>=void
    over->install
    init->env_arg
        path=<local_path>
    over->env_arg
over->tool
# 脚本: 取消shell代理
info->script
    platform: x64-win
    name: unproxy
    version: 1.0
    website: void
    local_path: {vpkg_script}/unproxy.bat
    init->content
        @echo off
        set http_proxy=
        set https_proxy=
        echo info-}remove the proxy
    over->content
over->script
# 脚本: 设置代理
info->script
    platform: x64-win
    name: proxy_clash
    version: v1.0
    website: void
    local_path: {vpkg_script}/proxy_clash.bat
    init->content
        @echo off
        set http_proxy=127.0.0.1:7890
        set https_proxy=127.0.0.1:7890
        echo info-}set the proxy to http://127.0.0.1:7890
    over->content
over->script
# 脚本: 设置代理
info->script
    platform: x64-win
    name: proxy_v2ray
    version: v1.0
    website: void
    local_path: {vpkg_script}/proxy_v2ray.bat
    init->content
        @echo off
        set http_proxy=127.0.0.1:7880
        set https_proxy=127.0.0.1:7880
        echo info-}set the proxy to http://127.0.0.1:7880
    over->content
over->script
"""


# ================= 核心功能函数 =================
# ================= 00.初始化 =================
def init_program() -> str:
    global vpkg_root, vpkg_root_system, vpkg_root_tool, vpkg_root_script
    global vpkg_root_cache, vpkg_root_extra, vpkg_conf_path, vpkg_conf_symbol
    global vpkg_info, vpkg_infoFmt, vpkg_info_kwOrder
    global vpkg_tool, vpkg_toolFmt, vpkg_tool_kwOrder
    global vpkg_script, vpkg_scriptFmt, vpkg_script_kwOrder
    global vpkg_retvalu, vpkg_cmd, vpkg_zip_ext, vpkg_tool_basic
    global vpkg_download_proxy, vpkg_conf, vpkg_script_deps

    # 判断是否是 PyInstaller 打包后的环境
    if getattr(sys, "frozen", False):
        vpkg_root = _func_aux.path_dir(sys.executable)
    else:
        vpkg_root = _func_aux.path_dir(_func_aux.path_abs(__file__))
    vpkg_root = _func_aux.path_norm(vpkg_root)

    vpkg_conf_path = f"{vpkg_root}/vpkg.cnf"
    vpkg_conf_symbol = ["info->vpkg", "info->tool", "info->script"]

    # 路径模板（由 extra_config 内的闭包最终解析）
    vpkg_root_system = "{vpkg_root}/{platform}"
    vpkg_root_tool = "{vpkg_root_system}/tool"
    vpkg_root_script = "{vpkg_root_system}/script"
    vpkg_root_cache = "{vpkg_root_system}/cache"
    vpkg_root_extra = "{vpkg_root_system}/cache/extra_dir"

    # vpkg_info
    vpkg_info_kwOrder = ["platform", "name", "version", "website", "autor", "publish", "description", "switch_proxy", "switch_downTool"]
    vpkg_infoFmt = {
        "platform": "x64-win",
        "name": "vpkg",
        "version": "v20261112",
        "website": "https://github.com/vgtxc/vpkg",
        "autor": "vgtxc",
        "publish": "20261112",
        "description": "A lightWight portable software package manager!!!",
        "switch_proxy": False,
        "switch_downTool": "wget",
    }
    vpkg_info = dict(vpkg_infoFmt)   # ★ 关键：用默认值填充，避免配置文件缺失时 KeyError

    # vpkg_tool
    vpkg_tool_kwOrder = ["platform", "name", "version", "website", "local_path", "symbol_excu", "install", "env_arg", "install_statu"]
    vpkg_toolFmt = {k: str() for k in vpkg_tool_kwOrder}
    vpkg_tool = {}

    # vpkg_script
    vpkg_script_kwOrder = ["platform", "name", "version", "website", "local_path", "content", "install_statu"]
    vpkg_scriptFmt = {k: str() for k in vpkg_script_kwOrder}
    vpkg_script = {}
    vpkg_script_deps = {}            # ★ 脚本跨条目tool依赖表

    # 环境 & 命令
    vpkg_tool_basic = ["a7z", "aria2"]
    vpkg_retvalu = "ugv_retvalu"
    vpkg_cmd = ["help", "list", "install", "remove", "shell", "excu", "gen_conf", "conf", "clean_cache", "clean"]

    # 压缩包后缀
    vpkg_zip_ext = {
        "single_file": (".7z", ".zip", ".rar", ".7z.exe"),
        "multi_7z": tuple(f".7z.{i:03d}" for i in range(1, 7)),
        "multi_zip": tuple(f".zip.{i:03d}" for i in range(1, 7)),
        "multi_rar": tuple(f".part{i:03d}.rar" for i in range(1, 7)),
        "default": (".7z", ".zip", ".rar", ".7z.exe", ".7z.001", ".zip.001", ".part001.rar"),
        "filter": (
            ".7z", ".zip", ".rar", ".7z.exe",
            *[f".7z.{i:03d}" for i in range(1, 7)],
            *[f".zip.{i:03d}" for i in range(1, 7)],
            *[f".part{i:03d}.rar" for i in range(1, 7)],
        ),
    }

    # 下载代理
    vpkg_download_proxy = {
        "https://github.com/": "https://xget.xi-xu.me/gh/",
        "https://gist.github.com/": "https://xget.xi-xu.me/gist/",
        "https://gitlab.com/": "https://xget.xi-xu.me/gl/",
        "https://gitea.com/": "https://xget.xi-xu.me/gitea/",
        "https://codeberg.org/": "https://xget.xi-xu.me/codeberg/",
        "https://sourceforge.net/": "https://xget.xi-xu.me/sf/",
        "https://android.googlesource.com/": "https://xget.xi-xu.me/aosp/",
        "https://huggingface.co/": "https://xget.xi-xu.me/hf/",
        "https://civitai.com/": "https://xget.xi-xu.me/civitai/",
        "https://registry.npmjs.org/": "https://xget.xi-xu.me/npm/",
        "https://pypi.org/": "https://xget.xi-xu.me/pypi/",
        "https://repo.anaconda.com/": "https://xget.xi-xu.me/conda/",
        "https://conda.anaconda.org/": "https://xget.xi-xu.me/conda/community/",
        "https://repo1.maven.org/": "https://xget.xi-xu.me/maven/",
        "https://downloads.apache.org/": "https://xget.xi-xu.me/apache/",
        "https://plugins.gradle.org/": "https://xget.xi-xu.me/gradle/",
        "https://github.com/Homebrew/": "https://xget.xi-xu.me/homebrew/",
        "https://rubygems.org/": "https://xget.xi-xu.me/rubygems/",
        "https://cran.r-project.org/": "https://xget.xi-xu.me/cran/",
        "https://www.cpan.org/": "https://xget.xi-xu.me/cpan/",
        "https://tug.ctan.org/": "https://xget.xi-xu.me/ctan/",
        "https://proxy.golang.org/": "https://xget.xi-xu.me/golang/",
        "https://api.nuget.org/": "https://xget.xi-xu.me/nuget/",
        "https://crates.io/": "https://xget.xi-xu.me/crates/",
        "https://repo.packagist.org/": "https://xget.xi-xu.me/packagist/",
        "https://dl.flathub.org/": "https://xget.xi-xu.me/flathub/",
        "https://deb.debian.org/": "https://xget.xi-xu.me/debian/",
        "https://archive.ubuntu.com/": "https://xget.xi-xu.me/ubuntu/",
        "https://mirrors.kernel.org/fedora/": "https://xget.xi-xu.me/fedora/",
        "https://download.rockylinux.org/": "https://xget.xi-xu.me/rocky/",
        "https://download.opensuse.org/": "https://xget.xi-xu.me/opensuse/",
        "https://geo.mirror.pkgbuild.com/": "https://xget.xi-xu.me/arch/",
        "https://arxiv.org/": "https://xget.xi-xu.me/arxiv/",
        "https://f-droid.org/": "https://xget.xi-xu.me/fdroid/",
        "https://updates.jenkins.io/": "https://xget.xi-xu.me/jenkins/",
    }
    return vpkg_retvalu


# ================= 01.配置解析 =================
def extra_config() -> str:
    def _resolve(text: str, platform: str, name: str, version: str, local_path: str) -> str:
        for placeholder, value in (
            ("{vpkg_root}", vpkg_root),
            ("{vpkg_system}", vpkg_root_system),
            ("{vpkg_tool}", vpkg_root_tool),
            ("{vpkg_script}", vpkg_root_script),
            ("{vpkg_cache}", vpkg_root_cache),
            ("<platform>", platform),
            ("<name>", name),
            ("<version>", version),
            ("<website>", version),           # 保留历史行为
            ("<local_path>", local_path),
            ("<symbol_excu>", local_path),    # 保留历史行为
        ):
            text = _func_aux.replace(text, placeholder, value)
        return text

    def _item_match() -> str:
        user_content = _func_aux.read_text(vpkg_conf_path, "")
        # ★ 默认在前，用户在后（用户覆盖默认）
        merged = vpkg_conf_default + "\n" + user_content
        merged = _func_aux.remove_comment(merged)
        lines = _func_aux.nonempty_lines(merged)
        splits = [i for i, ln in enumerate(lines) if ln.strip() in vpkg_conf_symbol]
        splits.append(len(lines))
        for b in range(len(splits) - 1):
            block = lines[splits[b]:splits[b + 1]]
            if not block:
                continue
            head, tail = block[0].strip(), block[-1].strip()
            # ---------- info->vpkg ----------
            if head == "info->vpkg" and tail == "over->vpkg":
                kv = {}
                for ln in block[1:-1]:
                    stripped = ln.strip()
                    if not stripped or ":" not in stripped:
                        log_erro("erro->func:<extra_config>...config file sftw syntax panic!!!")
                        log_warn("\n".join(block))
                        return vpkg_retvalu
                    k, _, v = stripped.partition(":")
                    kv[k.strip()] = v.strip()
                for key in vpkg_info_kwOrder:
                    if key not in kv:
                        continue
                    if key == "switch_proxy":
                        vpkg_info[key] = _func_aux.to_bool(kv[key])
                        continue
                    if key == "switch_downTool":
                        vpkg_info[key] = kv[key]
                        continue
                    vpkg_info[key] = kv[key]
                continue
            # ---------- info->tool ----------
            if head == "info->tool" and tail == "over->tool":
                head_keys = ["platform", "name", "version", "website", "local_path", "symbol_excu"]
                if len(block) < 1 + len(head_keys) + 1:
                    log_erro("erro->func:<extra_config>...config file tool syntax panic!!!")
                    log_warn("\n".join(block))
                    continue
                kv = {}
                ok = True
                for j, k in enumerate(head_keys):
                    line = block[1 + j].strip()
                    if not line.startswith(f"{k}:"):
                        ok = False
                        break
                    kv[k] = line[len(k) + 1:].strip()
                if not ok:
                    log_erro("erro->func:<extra_config>...config file tool syntax panic!!!")
                    log_warn("\n".join(block))
                    continue
                if kv["platform"] != vpkg_info["platform"]:
                    log_warn(f"warn->{kv['name']}...{kv['platform']}...not match system platform...{vpkg_info['platform']}!!!")
                    continue
                install = {}
                env_arg = {}
                state = None
                for line in block[1 + len(head_keys):-1]:
                    stripped = line.strip()
                    if stripped == "init->install":
                        state = "install"
                        continue
                    if stripped == "over->install":
                        state = None
                        continue
                    if stripped == "init->env_arg":
                        state = "env_arg"
                        continue
                    if stripped == "over->env_arg":
                        state = None
                        continue
                    if state and stripped and "=" in stripped:
                        k, _, v = stripped.partition("=")
                        k, v = k.strip(), v.strip()
                        target = install if state == "install" else env_arg
                        target.setdefault(k, []).append(v)
                vpkg_tool[kv["name"]] = {
                    "platform": kv["platform"],
                    "name": kv["name"],
                    "version": kv["version"],
                    "website": kv["website"],
                    "local_path": kv["local_path"],
                    "symbol_excu": kv["symbol_excu"],
                    "install": install,
                    "env_arg": env_arg,
                }
                continue
            # ---------- info->script ----------
            if head == "info->script" and tail == "over->script":
                head_keys = ["platform", "name", "version", "website", "local_path"]
                if len(block) < 1 + len(head_keys) + 1:
                    log_erro("erro->func:<extra_config>...config file script syntax panic!!!")
                    log_warn("\n".join(block))
                    continue
                kv = {}
                ok = True
                for j, k in enumerate(head_keys):
                    line = block[1 + j].strip()
                    if not line.startswith(f"{k}:"):
                        ok = False
                        break
                    kv[k] = line[len(k) + 1:].strip()
                if not ok:
                    log_erro("erro->func:<extra_config>...config file script syntax panic!!!")
                    log_warn("\n".join(block))
                    continue
                if kv["platform"] != vpkg_info["platform"]:
                    log_warn(f"warn->{kv['name']}...{kv['platform']}...not match system platform...{vpkg_info['platform']}!!!")
                    continue
                content_lines = []
                in_content = False
                for line in block[1 + len(head_keys):-1]:
                    stripped = line.strip()
                    if stripped == "init->content":
                        in_content = True
                        continue
                    if stripped == "over->content":
                        in_content = False
                        continue
                    if in_content:
                        content_lines.append(line[8:] if len(line) >= 8 else line)
                content = "".join(ln + "\n" for ln in content_lines if ln)
                vpkg_script[kv["name"]] = {
                    "platform": kv["platform"],
                    "name": kv["name"],
                    "version": kv["version"],
                    "website": kv["website"],
                    "local_path": kv["local_path"],
                    "content": content,
                }
                continue
        return vpkg_retvalu

    def _item_extra() -> str:
        for tool in vpkg_tool.values():
            platform, name, version = tool["platform"], tool["name"], tool["version"]
            new_lp = _resolve(tool["local_path"], platform, name, version, tool["local_path"])
            new_sym = _resolve(tool["symbol_excu"], platform, name, version, new_lp)
            tool["local_path"] = new_lp
            tool["symbol_excu"] = new_sym
            tool["install"] = {
                _resolve(k, platform, name, version, new_lp):
                    [_resolve(v, platform, name, version, new_lp) for v in vs]
                for k, vs in tool["install"].items()
            }
            tool["env_arg"] = {
                _resolve(k, platform, name, version, new_lp):
                    [_resolve(v, platform, name, version, new_lp) for v in vs]
                for k, vs in tool["env_arg"].items()
            }
        # script 解引用（保留原历史行为：<name>/<version> 用 platform 替换）
        for script in vpkg_script.values():
            lp = script["local_path"]
            platform = script["platform"]
            for k, v in (
                ("{vpkg_root}", vpkg_root),
                ("{vpkg_system}", vpkg_root_system),
                ("{vpkg_tool}", vpkg_root_tool),
                ("{vpkg_script}", vpkg_root_script),
                ("{vpkg_cache}", vpkg_root_cache),
                ("<platform>", platform),
                ("<name>", platform),
                ("<version>", platform),
            ):
                lp = _func_aux.replace(lp, k, v)
            script["local_path"] = lp
        # ★ 跨条目引用解析(自引用已完成, 满足"只允许向前引用")
        # 引用失败: 输出错误并停止, 将相应对象从字典中删除; script失败则不创建该脚本
        for tool_name in list(vpkg_tool.keys()):
            tool = vpkg_tool[tool_name]
            ok = True
            new_lp, r1 = _func_aux.resolve_cross_ref(tool["local_path"])
            new_sym, r2 = _func_aux.resolve_cross_ref(tool["symbol_excu"])
            ok = r1 and r2
            new_install = {}
            if ok:
                for k, vs in tool["install"].items():
                    nk, rk = _func_aux.resolve_cross_ref(k)
                    nvs = []
                    rv_all = rk
                    for v in vs:
                        nv, rv = _func_aux.resolve_cross_ref(v)
                        nvs.append(nv)
                        rv_all = rv_all and rv
                    if not rv_all:
                        ok = False
                        break
                    new_install[nk] = nvs
            new_env = {}
            if ok:
                for k, vs in tool["env_arg"].items():
                    nk, rk = _func_aux.resolve_cross_ref(k)
                    nvs = []
                    rv_all = rk
                    for v in vs:
                        nv, rv = _func_aux.resolve_cross_ref(v)
                        nvs.append(nv)
                        rv_all = rv_all and rv
                    if not rv_all:
                        ok = False
                        break
                    new_env[nk] = nvs
            if not ok:
                log_erro(f"erro->cross ref failed, remove tool from repo...>{tool_name}<")
                del vpkg_tool[tool_name]
                continue
            tool["local_path"] = new_lp
            tool["symbol_excu"] = new_sym
            tool["install"] = new_install
            tool["env_arg"] = new_env
        for script_name in list(vpkg_script.keys()):
            script = vpkg_script[script_name]
            # ★ 解析前记录跨条目tool依赖(解析后占位符消失, 必须先提取)
            deps = _func_aux.extract_tool_refs(script["local_path"])
            for d in _func_aux.extract_tool_refs(script["content"]):
                if d not in deps:
                    deps.append(d)
            vpkg_script_deps[script_name] = deps
            new_lp, r1 = _func_aux.resolve_cross_ref(script["local_path"])
            new_content, r2 = _func_aux.resolve_cross_ref(script["content"])
            if not (r1 and r2):
                log_erro(f"erro->cross ref failed, stop create script and remove from repo...>{script_name}<")
                del vpkg_script[script_name]
                vpkg_script_deps.pop(script_name, None)
                continue
            script["local_path"] = new_lp
            script["content"] = new_content
        return vpkg_retvalu

    def _item_check() -> str:
        platform = vpkg_info["platform"]
        for kind in (vpkg_tool, vpkg_script):
            for name in list(kind.keys()):
                if kind[name]["platform"] != platform:
                    del kind[name]
                    if kind is vpkg_script:
                        vpkg_script_deps.pop(name, None)
        # 创建必要的文件目录(递归创建, 避免父目录缺失导致失败)
        for d in (vpkg_root_cache, vpkg_root_tool, vpkg_root_script):
            if not _func_aux.exists(d):
                _func_aux.makedirs(d)
                log_warn(f"info->creat dir...>{d}<")
        # 检查安装状态
        for tool in vpkg_tool.values():
            tool["install_statu"] = _func_aux.exists(tool["symbol_excu"])
        for script in vpkg_script.values():
            script["install_statu"] = _func_aux.exists(script["local_path"])

        def unique_handle() -> str:
            # pixi特殊处理: prefix条目已在默认配置中声明(跨条目引用pixi),
            # 仅在pixi已安装时刷新其状态, 避免覆盖用户自定义content
            if "pixi" in vpkg_tool and vpkg_tool["pixi"]["install_statu"]:
                if "prefix" in vpkg_script:
                    vpkg_script["prefix"]["install_statu"] = _func_aux.exists(vpkg_script["prefix"]["local_path"])
            return vpkg_retvalu

        unique_handle()
        return vpkg_retvalu

    def vpkg_root_extra() -> str:
        global vpkg_root_system, vpkg_root_tool, vpkg_root_script
        global vpkg_root_cache, vpkg_root_extra
        platform = vpkg_info["platform"]
        vpkg_root_system = f"{vpkg_root}/{platform}"
        vpkg_root_tool = f"{vpkg_root_system}/tool"
        vpkg_root_script = f"{vpkg_root_system}/script"
        vpkg_root_cache = f"{vpkg_root_system}/cache"
        vpkg_root_extra = f"{vpkg_root_system}/cache/extra_dir"
        return vpkg_retvalu

    def _install_script() -> str:
        for script_name, script in vpkg_script.items():
            if script["install_statu"]:
                continue
            # ★ 需求1: 跨引用tool未安装 -> 不创建脚本(保留条目, 待tool安装后补建)
            if not _func_aux.script_deps_installed(script_name):
                log_warn(f"warn->script deps tool not installed, skip create...>{script_name}<...deps...>{vpkg_script_deps.get(script_name, [])}<")
                continue
            _func_aux.write_text(script["local_path"], script["content"])
            script["install_statu"] = True
            log_info(f"info->func:extra_config._install_script, install script...>{script['local_path']}<")
        return vpkg_retvalu

    if not _func_aux.exists(vpkg_conf_path):
        log_warn(f"warn->config file miss...>{vpkg_conf_path}<")
    _item_match()     # 内部已处理文件缺失 + 默认配置填充
    vpkg_root_extra() # 用最新 platform 计算 5 个 root
    _item_extra()
    _item_check()
    _install_script()
    return vpkg_retvalu


# ================= 02.命令解析 =================
def extra_command() -> str:
    def _check_basic_sftw_statu() -> bool:
        ok = True   # ★ 修复：初始值应为 True
        for name in vpkg_tool_basic:
            if not vpkg_tool.get(name, {}).get("install_statu", False):
                ok = False
                log_erro(f"erro->lack of basic sftw...>{name}<")
        return ok

    def _get_cli_arg() -> tuple:
        if len(sys.argv) == 1:
            return (vpkg_retvalu, [])
        return (sys.argv[1], sys.argv[2:])

    def _clean_dir(aim_path: str) -> str:
        return _func_aux.clean_dir(aim_path)

    def _system_run_cmd(cmd) -> bool:
        return _func_aux.system_run_cmd(cmd)

    def _file_download(file_url: str, out_dir: str) -> bool:
        real_url = file_url
        if vpkg_info["switch_proxy"]:
            for prefix, xget in vpkg_download_proxy.items():
                if prefix in real_url:
                    real_url = _func_aux.replace(real_url, prefix, xget)
        select_downTool = vpkg_info["switch_downTool"]
        cmd = list()
        aria2_statu = vpkg_tool["aria2"]["install_statu"]
        aria2_excu = vpkg_tool["aria2"]["symbol_excu"]
        wget_statu = vpkg_tool["wget"]["install_statu"]
        wget_excu = vpkg_tool["wget"]["symbol_excu"]
        if aria2_statu and select_downTool == "aria2":
            cmd = [aria2_excu, real_url, f"--dir={out_dir}", "--allow-overwrite=true", "--max-connection-per-server=16"]
        if wget_statu and select_downTool == "wget":
            cmd = [wget_excu, "-P", out_dir, real_url]
        if len(cmd) == 0:
            log_erro("erro->no download tool (aria2 or wget)...")
            return False
        log_info(f"info->running command...\n\t{' '.join(cmd)}")
        result = _func_aux.run_cmd(cmd)
        if result.returncode != 0:
            log_erro(f"erro->download failed (code={result.returncode}): {file_url}")
        return result.returncode == 0

    def _file_unzip(file_path: str, out_dir: str) -> bool:
        exe = vpkg_tool["a7z"]["symbol_excu"]
        cmd = [exe, "x", file_path, "-o" + out_dir, "-y"]
        log_info(f"info->running command...\n\t{' '.join(cmd)}")
        result = _func_aux.run_cmd(cmd)
        if result.returncode != 0:
            log_erro(f"erro->unzip failed (code={result.returncode}): {file_path}")
        return result.returncode == 0

    def _cmd_help(cmd_valu: list) -> str:
        log_warn("info->vpkg sftw info start!!!")
        for k, v in vpkg_info.items():
            log_info(f"\t{k:<12}->\t{v}")
        log_warn("info->vpkg usage...>vpkg [command] [argument]<")
        for c in vpkg_cmd:
            log_info(f"\tsupport command: {c}")
        log_warn("info->vpkg sftw info end!!!")
        return vpkg_retvalu

    def _cmd_list(cmd_valu: list) -> str:
        log_warn("info->list software install status!!!")
        log_info("\t" + "-" * 40)
        log_info("\t%-15s->%-15s->%-10s" % ("tool_name", "install_status", "website"))
        log_info("\t" + "-" * 40)
        for tool in vpkg_tool.values():
            if tool["install_statu"]:
                log_info("\t%-15s->%-15s->%-10s" % (tool["name"], True, tool["website"]))
            else:
                log_erro("\t%-15s->%-15s->%-10s" % (tool["name"], False, tool["website"]))
        log_info("\n")
        log_info("\t" + "-" * 40)
        log_info("\t%-15s->%-15s->%-10s" % ("script_name", "install_status", "website"))
        log_info("\t" + "-" * 40)
        for script in vpkg_script.values():
            if script["install_statu"]:
                log_info("\t%-15s->%-15s->%-10s" % (script["name"], True, script["website"]))
            else:
                log_erro("\t%-15s->%-15s->%-10s" % (script["name"], False, script["website"]))
        log_info("\t" + "-" * 40)
        return vpkg_retvalu

    def _cmd_shell(cmd_valu: list) -> str:
        origin_var = os.environ.copy()
        shell_var = {}
        path_key = "PATH"
        for k in origin_var.keys():
            shell_var[k] = _func_aux.path_norm(origin_var[k])
            if k.lower() == "path":
                path_key = k
        for tool in vpkg_tool.values():
            if not tool["install_statu"]:
                continue
            for k, vlist in tool["env_arg"].items():
                val = ";".join(vlist)
                existing = next((ek for ek in shell_var if ek.lower() == k.lower()), None)
                if existing:
                    shell_var[existing] = f"{shell_var[existing]};{val}"
                else:
                    shell_var[k] = val
        shell_var[path_key] = f"{shell_var[path_key]};{vpkg_root_script}"
        if os.name == "nt":
            new_shell_arg = "title vpkg && prompt (vpkg) $P$G"
            _func_aux.run_cmd(["cmd", "/k", new_shell_arg])
            sys.exit(0)
        return vpkg_retvalu

    def _cmd_install(tool_name: str) -> str:
        def _install_script(script_name: str) -> str:
            if script_name not in vpkg_script:
                log_erro(f"erro->not exist script config...>{script_name}<")
                return vpkg_retvalu
            # ★ 需求1门控: 依赖tool未全部安装则不创建
            if not _func_aux.script_deps_installed(script_name):
                log_warn(f"warn->script deps tool not installed, skip create...>{script_name}<")
                return vpkg_retvalu
            script = vpkg_script[script_name]
            _func_aux.write_text(script["local_path"], script["content"])
            script["install_statu"] = True
            return vpkg_retvalu

        def _install_sftw(tool_name: str) -> str:
            cache_dir = vpkg_root_cache
            extra_dir = f"{cache_dir}/extra_dir"
            _clean_dir(cache_dir)
            _func_aux.makedirs(extra_dir)
            cache_init_file, _ = _func_aux.scandir_files_dirs(cache_dir)
            for install_dir, url_list in vpkg_tool[tool_name]["install"].items():
                _func_aux.makedirs(install_dir)
                _clean_dir(install_dir)
                for url in url_list:
                    if not _file_download(url, cache_dir):
                        log_erro(f"erro->abort install {tool_name}, download failed")
                        return vpkg_retvalu
                cache_over_file, _ = _func_aux.scandir_files_dirs(cache_dir)
                download_file_list = _func_aux.list_differ(cache_init_file, cache_over_file)
                pack_file, move_file = [], []
                for idx in download_file_list:
                    file = _func_aux.path_base(idx)
                    ispack = any(_func_aux.endswith(file, ext) for ext in vpkg_zip_ext["default"])
                    (pack_file if ispack else move_file).append(idx)
                for idx in pack_file:
                    _clean_dir(extra_dir)
                    _file_unzip(idx, extra_dir)
                    unpack_dir = _func_aux.get_stop_dir(extra_dir)
                    _func_aux.copy_tree(unpack_dir, install_dir)
                for idx in move_file:
                    file = _func_aux.path_base(idx)
                    new_file = _func_aux.path_join(install_dir, file)
                    _func_aux.rename(idx, new_file)
            return vpkg_retvalu

        def unique_handle(tool_name: str) -> str:
            # ★ 需求2: tool安装成功后, 安装所有跨引用该tool的脚本
            for script_name, deps in vpkg_script_deps.items():
                if tool_name in deps and script_name in vpkg_script:
                    if _func_aux.script_deps_installed(script_name):
                        _install_script(script_name)
                        log_info(f"info->install cross-ref script for...>{tool_name}<...>{script_name}<")
            if tool_name == "pixi":
                log_info("info->install DLC(init home) for...>pixi<")
                pixi_excu = vpkg_tool["pixi"]["symbol_excu"]
                pixi_home = vpkg_tool["pixi"]["local_path"]
                _system_run_cmd([pixi_excu, "init", pixi_home])
            if tool_name == "python":
                log_info("info->install DLC(pip) for...>python<")
                path_install = list(vpkg_tool[tool_name]["install"].keys())[0]
                file_pth, file_pip, file_py = "", "", ""
                for idx in os.scandir(path_install):
                    fp = idx.path
                    if _func_aux.endswith(fp, "._pth"):
                        file_pth = fp
                    if _func_aux.endswith(fp, "get-pip.py"):
                        file_pip = fp
                    if _func_aux.endswith(fp, "python.exe"):
                        file_py = fp
                if file_pth:
                    new_content = _func_aux.replace(_func_aux.read_text(file_pth), "#import site", "import site")
                    _func_aux.write_text(file_pth, new_content)
                if file_pth and file_pip and file_py:
                    _system_run_cmd([file_py, file_pip])
            if tool_name == "rust":
                log_info("info->install DLC for...>rust<")
                rust_env = vpkg_tool["rust"]["env_arg"]
                os.environ["rustup_home"] = rust_env["rustup_home"][0]
                os.environ["cargo_home"] = rust_env["cargo_home"][0]
                _system_run_cmd([vpkg_tool["rust"]["symbol_excu"]])
            if tool_name == "lua":
                log_info("info->install DLC(lua.exe copy) for...>lua<")
                lua_root = vpkg_tool["lua"]["local_path"]
                lua_excu = vpkg_tool["lua"]["symbol_excu"]
                # 修复：不要被 luac* 覆盖（lua55.exe 才是解释器）
                lua_excu_copy = f"{lua_root}/lua.exe"
                if not _func_aux.exists(lua_excu_copy):
                    _func_aux.copy_file(lua_excu, lua_excu_copy)
                # luarocks_config脚本由默认配置声明(跨条目引用lua), 已由上方通用段补建
            if tool_name == "vcpkg":
                log_info("info->install DLC(vcpkg.exe) for...>vcpkg<")
                vcpkg_local_root = vpkg_tool["vcpkg"]["local_path"]
                _system_run_cmd([f"{vcpkg_local_root}/bootstrap-vcpkg.bat"])
            if tool_name == "msvc_kit":
                log_info("info->install DLC(msvc_kit) for...>msvc_kit<")
                msvc_kit_root = vpkg_tool["msvc_kit"]["local_path"]
                msvc_kit_excu = vpkg_tool["msvc_kit"]["symbol_excu"]
                msvc_kit_excu_copy = f"{msvc_kit_root}/msvc_kit.exe"
                if not _func_aux.exists(msvc_kit_excu_copy):
                    _func_aux.copy_file(msvc_kit_excu, msvc_kit_excu_copy)
                _system_run_cmd([msvc_kit_excu_copy, "bundle", "--accept-license",
                                 "--arch", "x64", "--output", msvc_kit_root])

        def _run(tool_name: str) -> str:
            log_info("info->cheak the repo for aim sftw...")
            if not tool_name or tool_name == vpkg_retvalu:
                log_erro("erro->command install argu is empty...")
                return vpkg_retvalu
            if tool_name not in vpkg_tool:
                log_erro(f"erro->platform...>{vpkg_info['platform']}<...the repo not contain...>{tool_name}<")
                return vpkg_retvalu
            log_info("info->check the basic sftw...")
            if not _check_basic_sftw_statu():    # ★ 修复：去掉函数对象 == False 的错误比较
                log_erro(f"erro->lack of basic sftw...>{vpkg_tool_basic}<")
                return vpkg_retvalu
            if vpkg_tool[tool_name]["install_statu"]:
                log_info(f"info->the sftw >{tool_name}< already install!!!")
                return vpkg_retvalu
            _install_sftw(tool_name)
            # ★ 先确认安装成功并刷新状态, 再触发依赖脚本补建(需求2)
            if not _func_aux.exists(vpkg_tool[tool_name]["symbol_excu"]):
                log_erro(f"erro->install faild...>{tool_name}<")
                return vpkg_retvalu
            vpkg_tool[tool_name]["install_statu"] = True
            unique_handle(tool_name)
            log_info(f"info->install success...>{tool_name}<")
            return vpkg_retvalu

        _run(tool_name)
        return vpkg_retvalu

    def _cmd_remove(tool_name: str) -> str:
        if tool_name in vpkg_tool_basic:
            log_erro(f"erro->can not remove the basic sftw...>{tool_name}<")
            return vpkg_retvalu
        if tool_name not in vpkg_tool:
            log_erro(f"erro->repo not exist...>{tool_name}<")
            return vpkg_retvalu
        if not vpkg_tool[tool_name]["install_statu"]:
            log_erro(f"erro->not install the sftw...>{tool_name}<")
            return vpkg_retvalu
        install_path = vpkg_tool[tool_name]["local_path"]
        install_path_father = _func_aux.path_split(install_path)[0]
        _func_aux.remove_tree(install_path)
        if _func_aux.exists(install_path_father) and len(os.listdir(install_path_father)) == 0:
            _func_aux.remove_tree(install_path_father)
        vpkg_tool[tool_name]["install_statu"] = False

        # 特殊处理
        def unique_handle(tool_name: str) -> str:
            # ★ 需求3: tool卸载成功后, 删除所有跨引用该tool的脚本文件
            # 仅删文件并置状态False, 保留条目与依赖表, 便于重装tool后自动重建
            for script_name, deps in vpkg_script_deps.items():
                if tool_name in deps and script_name in vpkg_script:
                    script = vpkg_script[script_name]
                    _func_aux.remove_file(script["local_path"])
                    script["install_statu"] = False
                    log_warn(f"warn->remove cross-ref script for...>{tool_name}<...>{script_name}<")
            return vpkg_retvalu
        unique_handle(tool_name)
        log_warn(f"warn->success remove sftw...>{tool_name}<")
        return vpkg_retvalu

    def _cmd_excu(cmd_valu: list) -> bool:
        if not cmd_valu:
            log_erro("erro->command excu argument is empty...")
            return False
        tool_name = cmd_valu[0]
        if tool_name in vpkg_tool:
            cmd = [vpkg_tool[tool_name]["symbol_excu"], *cmd_valu[1:]]
        elif tool_name in vpkg_script:
            cmd = ["cmd", "/k", vpkg_script[tool_name]["local_path"], *cmd_valu[1:]]
        else:
            log_erro(f"erro->platform...>{vpkg_info['platform']}<...repo not exist...>{tool_name}<")
            return False
        log_info(f"info->running command...\n\t{' '.join(cmd)}")
        result = _func_aux.run_cmd(cmd)
        if result.returncode != 0:
            log_erro("erro->running command...erro exit!!!")
        return result.returncode == 0

    def _cmd_gen_conf(cmd_valu: list) -> str:
        out_file = f"{vpkg_root}/tmp.cnf"
        _func_aux.write_text(out_file, vpkg_conf_default)
        log_warn(f"warn->export conf to...>{out_file}<")
        return vpkg_retvalu

    def _cmd_conf(cmd_valu: list) -> str:
        """
        修改配置文件中的 info->vpkg 块。
        用法:
            vpkg conf list
            vpkg conf reset
            vpkg conf key=value [key=value ...]
        规则:
            1.只能修改 info->vpkg 块;
            2.配置文件存在且有 info->vpkg: 直接修改;
            3.配置文件存在但无 info->vpkg: 追加默认 info->vpkg 后修改;
            4.配置文件不存在: 创建配置文件并写入默认 info->vpkg 后修改。
        """
        def _get_default_vpkg_block() -> str:
            block = _func_aux.extract_config_block(vpkg_conf_default, "info->vpkg", "over->vpkg")
            if not block:
                log_erro("erro->default config missing info->vpkg block!!!")
            return block

        def _ensure_conf_file_and_vpkg_block() -> str:
            # 确保配置文件存在且包含 info->vpkg 块, 返回当前配置文件内容
            default_block = _get_default_vpkg_block()
            if not default_block:
                return ""
            if not _func_aux.exists(vpkg_conf_path):
                _func_aux.write_text(vpkg_conf_path, default_block)
                log_warn(f"warn->config file created...>{vpkg_conf_path}<")
                return default_block
            content = _func_aux.read_text(vpkg_conf_path, "")
            old_block = _func_aux.extract_config_block(content, "info->vpkg", "over->vpkg")
            if old_block:
                return content
            content = _func_aux.replace_config_block(content, "info->vpkg", "over->vpkg", default_block)
            _func_aux.write_text(vpkg_conf_path, content)
            log_warn(f"warn->append default info->vpkg block to config...>{vpkg_conf_path}<")
            return content

        def _parse_vpkg_block(block: str) -> dict:
            kv = {}
            for ln in _func_aux.split_lines(block):
                stripped = ln.strip()
                if not stripped:
                    continue
                if stripped in ("info->vpkg", "over->vpkg"):
                    continue
                if ":" not in stripped:
                    continue
                k, _, v = stripped.partition(":")
                k, v = k.strip(), v.strip()
                if k:
                    kv[k] = v
            return kv

        def _build_vpkg_block(kv: dict) -> str:
            # 按 vpkg_info_kwOrder 顺序生成 info->vpkg 块, 未知字段不写入
            lines = ["info->vpkg"]
            for key in vpkg_info_kwOrder:
                if key in kv:
                    value = kv[key]
                elif key in vpkg_info:
                    value = vpkg_info[key]
                else:
                    value = ""
                lines.append(f"    {key}: {value}")
            lines.append("over->vpkg")
            return _func_aux.join_lines(lines) + "\n"

        def _check_conf_kv(kv: dict) -> bool:
            ok = True
            for k, v in kv.items():
                if k not in vpkg_info_kwOrder:
                    log_erro(f"erro->conf unsupported info->vpkg keyword...>{k}<")
                    ok = False
                    continue
                if k == "switch_proxy":
                    if not _func_aux.is_bool_text(v):
                        log_erro("erro->conf switch_proxy must be True or False")
                        ok = False
                    continue
                if k == "switch_downTool":
                    if v not in ("wget", "aria2"):
                        log_erro("erro->conf switch_downTool must be wget or aria2")
                        ok = False
                    continue
                if "\n" in v or "\r" in v:
                    log_erro(f"erro->conf value can not contain newline...>{k}<")
                    ok = False
            return ok

        def _show_conf_usage():
            log_warn("info->vpkg conf usage:")
            log_info("\tvpkg conf list")
            log_info("\tvpkg conf reset")
            log_info("\tvpkg conf key=value")
            log_info("\tvpkg conf key=value key=value ...")
            log_warn("info->support info->vpkg keywords:")
            for key in vpkg_info_kwOrder:
                log_info(f"\t{key}")

        def _show_current_conf() -> str:
            content = _ensure_conf_file_and_vpkg_block()
            if not content:
                return vpkg_retvalu
            block = _func_aux.extract_config_block(content, "info->vpkg", "over->vpkg")
            kv = _parse_vpkg_block(block)
            log_warn("info->current info->vpkg config:")
            for key in vpkg_info_kwOrder:
                if key in kv:
                    log_info(f"\t{key:<16}-> {kv[key]}")
            return vpkg_retvalu

        def _reset_conf() -> str:
            content = _ensure_conf_file_and_vpkg_block()
            if not content:
                return vpkg_retvalu
            default_block = _get_default_vpkg_block()
            if not default_block:
                return vpkg_retvalu
            new_content = _func_aux.replace_config_block(content, "info->vpkg", "over->vpkg", default_block)
            _func_aux.write_text(vpkg_conf_path, new_content)
            log_warn(f"warn->reset info->vpkg config success...>{vpkg_conf_path}<")
            return vpkg_retvalu

        def _change_conf(change_kv: dict) -> str:
            content = _ensure_conf_file_and_vpkg_block()
            if not content:
                return vpkg_retvalu
            old_block = _func_aux.extract_config_block(content, "info->vpkg", "over->vpkg")
            old_kv = _parse_vpkg_block(old_block)
            if not _check_conf_kv(change_kv):
                log_erro("erro->conf modify aborted!!!")
                return vpkg_retvalu
            for k, v in change_kv.items():
                old_kv[k] = v
            new_block = _build_vpkg_block(old_kv)
            new_content = _func_aux.replace_config_block(content, "info->vpkg", "over->vpkg", new_block)
            _func_aux.write_text(vpkg_conf_path, new_content)
            log_warn(f"warn->modify info->vpkg config success...>{vpkg_conf_path}<")
            for k, v in change_kv.items():
                log_info(f"\t{k:<16}-> {v}")
            return vpkg_retvalu

        if not cmd_valu:
            _show_conf_usage()
            return vpkg_retvalu
        if len(cmd_valu) == 1 and cmd_valu[0] == "list":
            return _show_current_conf()
        if len(cmd_valu) == 1 and cmd_valu[0] == "reset":
            return _reset_conf()
        change_kv = _func_aux.parse_kv_args(cmd_valu)
        if not change_kv:
            _show_conf_usage()
            return vpkg_retvalu
        return _change_conf(change_kv)

    def _cmd_clean_cache(cmd_valu: list) -> str:
        """
        假删除 <platform>/cache:
        将 cache 重命名为 cache_bak_<时间戳> 保留备份, 再创建新的空 cache。
        用法:
            vpkg clean_cache            # 自动时间戳命名备份
            vpkg clean_cache mybak      # 自定义备份后缀 -> cache_bak_mybak
        """
        cache_dir = vpkg_root_cache
        suffix = cmd_valu[0] if cmd_valu else ""
        if suffix:
            # 备份后缀不允许路径分隔符, 防止越权写到其他目录
            if "/" in suffix or "\\" in suffix or ":" in suffix:
                log_erro(f"erro->clean_cache invalid backup suffix...>{suffix}<")
                return vpkg_retvalu
        try:
            _func_aux.fake_delete_dir(cache_dir, suffix)
        except OSError as e:
            log_erro(f"erro->clean_cache failed(file busy?)...>{e}<")
            return vpkg_retvalu
        # 重建解压子目录, 保持目录结构完整
        _func_aux.makedirs(vpkg_root_extra)
        log_info(f"info->clean_cache success...>{cache_dir}<")
        return vpkg_retvalu

    def _cmd_clean(cmd_valu: list) -> str:
        """
        真删除 <platform>/cache:
        直接删除整个 cache 目录, 不做任何备份保留, 然后重建空目录结构。
        用法:
            vpkg clean
        """
        cache_dir = vpkg_root_cache
        if not _func_aux.exists(cache_dir):
            log_warn(f"warn->not exists the dir...>{cache_dir}<")
        else:
            try:
                _func_aux.remove_tree(cache_dir)
                log_warn(f"warn->clean(remove) the dir...>{cache_dir}<")
            except OSError as e:
                log_erro(f"erro->clean failed(file busy?)...>{e}<")
                return vpkg_retvalu
        _func_aux.makedirs(cache_dir)
        _func_aux.makedirs(vpkg_root_extra)
        log_info(f"info->clean success...>{cache_dir}<")
        return vpkg_retvalu

    cmd_type, cmd_valu = _get_cli_arg()
    log_warn(f"warn->func extra_command: {cmd_type}...{cmd_valu}")
    if cmd_type not in vpkg_cmd:
        log_erro(f"erro->vpkg not support command...>{cmd_type}<")
        return vpkg_retvalu
    if cmd_type == "help":
        _cmd_help(cmd_valu)
    if cmd_type == "list":
        _cmd_list(cmd_valu)
    if cmd_type == "install":
        _cmd_install(_func_aux.first_or_empty(cmd_valu, vpkg_retvalu))
    if cmd_type == "remove":
        _cmd_remove(_func_aux.first_or_empty(cmd_valu, vpkg_retvalu))
    if cmd_type == "shell":
        _cmd_shell(cmd_valu)
    if cmd_type == "excu":
        _cmd_excu(cmd_valu)
    if cmd_type == "gen_conf":
        _cmd_gen_conf(cmd_valu)
    if cmd_type == "conf":
        _cmd_conf(cmd_valu)
    if cmd_type == "clean_cache":
        _cmd_clean_cache(cmd_valu)
    if cmd_type == "clean":
        _cmd_clean(cmd_valu)
    return vpkg_retvalu


def main() -> str:
    init_program()
    log_info(f"info->vpkg local_path...>{vpkg_root}<")
    log_info(f"info->vpkg config_file path...>{vpkg_conf_path}<")
    log_info(f"info->vpkg config_file exist...>{_func_aux.exists(vpkg_conf_path)}<")
    extra_config()
    extra_command()
    return vpkg_retvalu


if __name__ == "__main__":
    main()