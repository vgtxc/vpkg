//lastEdit=>2026.12.05-18:33
//lastEdit=>2026.11.25-22:39
//lastEdit=>2026.11.19-00:05
//lastEdit=>2026.11.06-01:08
//lastEdit=>2026.11.02-22:32
//creat:2025.10.01

thanks:
    deepseek
    Qwen

agent prompt
    1.文件说明: readme.txt为项目整体说明, vpkg.py为python源文件, vpkg_config.txt为配置文件;
    2.需求：使用纯xxx_lang实现vpkg.py的全部功能；
        2.1.必须使用单文件实现所有功能; 逻辑必须完全一致; 变量名函数的命名规则必须完全一致，严禁随意改变大小写;
        2.2.禁止随意使用(第三方库&系统调用&系统API), 减少第三方库依赖, 尽量使用内置库;
        2.3.init_program, extra_config, extra_command三个主函数;
        2.3.1.除去辅助函数外, 一切能闭包的函数全部闭包, 最好闭包结构保持一致;
        2.3.2.允许其他外部辅助函数;
        2.3.3.允许创建list, kv_map等数据结构;
        2.4.其他考虑情况;
        2.4.1.需要考虑超长路径名称, 字符串长度溢出;
        2.4.2.需要创建修改删除文件时的文件占用情况;
        2.5.反复调试, 确保能够编译通过, 确保所有功能正常运行;
    3.具体细节
        3.1.数据结构及其功能要求
        3.1.1.基础数据结构: list, kv_map; 两者均为有序数据结构, 必须拥有index属性(该属性缩写为idx);
            |-包含功能：init(初始化一个节点), append, insert, change, find, delete, print(打印结构体的所有节点信息);
            |-所有功能封装到同一个结构体, 通过类似kv_map.append()的方式进行调用;
        3.1.2.进阶数据结构: kvMap_info, kvMap_tool, kvMap_script; 均为有序数据结构, 必须拥有index属性(该属性缩写为idx);
            |-包含功能：init(初始化一个节点), append, insert, change, find, delete, print(打印结构体的所有节点信息), extra(通过字符串解析目标节点并添加到节点末尾);
            |-所有功能封装到同一个结构体, 通过类似kvMap_info.append()的方式进行调用;
            |-三大主函数之一extra_config通过调用各个数据结构的extra函数进行解析添加节点;
            |-若存在添加创建文本文件的功能通过kvMap_script.extra()在创建文件的形式进行创建; 此说明主要针对工具lua安装后配置文件config.lua的创建, pixi安装后以及检测时prefix.bat脚本的创建;
        3.1.3.全局默认配置vpkg_conf_default若能采用更优雅的换行字符串形式，尽量使用大块连续字符：
        3.2.函数要求
        3.2.1.所有特殊处理函数必须统一命名为unique_handle(); 尤其是对安装, 卸载, 软件检测中的内部闭包函数;
        3.2.2.所有辅助函数封装到一个统一的结构体_func_aux; 通过_func_aux.xxx()进行函数调用;
            |-辅助函数应当包括: 字符串处理, 路径处理, 文件新建修改删除功能;
            |-辅助函数也包括: 对list, kv_map, kvMap_info, kvMap_tool, kvMap_script结构体进行其他处理的功能;
        3.2.3.若函数无实际或无有意义的返回值时统一采取返回vpkg_retvalu变量;

reference:
    ----------------------------------------
    tool_name ->website   
    ----------------------------------------
    a7z                     ->https://www.7-zip.org/
    aria2                   ->https://github.com/aria2/aria2
    wget                    ->https://eternallybored.org/misc/wget/
    fastCapture             ->https://www.faststone.org/
    sublime                 ->https://www.sublimetext.com/
    ncnn_vulkan             ->https://github.com/BtbN/FFmpeg-Builds
    ffmpeg                  ->https://github.com/BtbN/FFmpeg-Builds
    git                     ->https://git-scm.com/
    pixi                    ->https://github.com/prefix-dev/pixi
    cmake                   ->https://github.com/Kitware/CMake
    xmake                   ->https://github.com/xmake-io/xmake
    vcpkg                   ->https://github.com/microsoft/vcpkg
    nodejs                  ->https://nodejs.org
    python                  ->https://www.python.org
    rust                    ->https://rust-lang.org/
    java                    ->https://www.java.com
    golang                  ->https://golang.google.cn/
    zig                     ->https://ziglang.org/
    vlang                   ->https://vlang.io/
    lua                     ->https://www.lua.org/
    lua_onePro              ->https://github.com/OneLuaPro/OneLuaPro
    mingw_w64               ->https://github.com/niXman/mingw-builds-binaries
    msvc_kit                ->https://github.com/loonghao/msvc-kit
    msvc_delphier           ->https://github.com/Delphier/MSVC
    msvc_chnlm              ->https://github.com/Delphier/MSVC
    w64devkit               ->https://github.com/skeeto/w64devkit
    mingw-lite              ->https://github.com/redpanda-cpp/mingw-lite
    llvm_mingw              ->https://github.com/mstorsjo/llvm-mingw
    llvm_msvc               ->https://github.com/aftermathlabs/llvm-msvc
    llvm_winlibs            ->https://github.com/brechtsanders/winlibs_mingw
    mingw_winlibs           ->https://github.com/brechtsanders/winlibs_mingw
    llvm_qt                 ->https://github.com/yuanpeirong/buildQt
    mingw_qt                ->https://github.com/yuanpeirong/buildQt
    msvc_qt                 ->https://github.com/yuanpeirong/buildQt
    motrix                  ->https://motrix.app/zh/
    Hiddify                 ->https://github.com/hiddify/hiddify-app
    FlClash                 ->https://github.com/chen08209/FlClash
    v2rayN                  ->https://github.com/2dust/v2rayN
    cheat_engine            ->https://www.cheatengine.org

v20261205
    v20261102
    项目说明
        >>>项目占位符: 
            ugv
        >>>项目文件:
            |-vpkg.py; 功能实现
            |-vpkg.cnf; 配置文件
            |-platform; 平台根目录, 目前仅支持[x64-win,x64-linux,x64-mac,x64-unix]
            |---cache; 临时文件夹
            |---|---extra_dir; 解压目标文件夹
            |---tool; 工具文件夹
            |---script; 脚本文件夹
        >>>vpkg.py中的核心dict:
            vpkg_info
            vpkg_tool
            vpkg_script
        >>>vpkg.cnf规范
            A.严格要求缩进;
            B.禁止同行注释,只允许单行使用“#”开头注释;
            C.条目[info->vpkg,info->tool,info->script]之间无顺序要求,关键词需要严格安装顺序[platform->name->version->website->local_path->symbol_excu->install,env_arg];
    vpkg.cnf说明
        1.只允许使用“#”进行单行注释
        2.合法的“条目(item)”
            |-item_type: [info->vpkg,info->tool,info->script]
            |-“info->vpkg”:vpkg软件信息
            |-“info->tool”:可安装工具信息
            |-“info->script”:创建的脚本信息
        3.“{}”:由python传入全局变量
            |-{vpkg_root}: vpkg.py,vpkg_config.txt等文件所在的路径
            |-{vpkg_system} = {vpkg_root}/{platform}
            |-{vpkg_cache} = {vpkg_root}/{platform}/cache
            |-{vpkg_tool} = {vpkg_root}/{platform}/tool
            |-{vpkg_script} = {vpkg_root}/{platform}/script
        3.“关键词<keyword>”:由python实现每个条目内部的自引用
            |-vpkg不允许内部自引用
            |-vpkg关键字顺序: platform,name,version,website,autor->publish->description
            |-tool关键词顺序及引用层级: platform,name,version,website->local_path->symbol_excu->install->env_arg
            |-script关键词顺序及引用层级: platform,name,version,website->local_path->content
            |-只允许向前引用关键词,在python中通过按顺序替换字符实现该功能
            |-支持的keyword: 可选platform/name/version/local_path/symbol_excu
            |-每个条目的关键字类型,数量,顺序必须严格匹配,匹配到的值可以为空,但关键字不能缺失
        3.“<item_type.item_name.keyword>”:由python实现跨条目的互相引用
            |-只允许向前引用,只允许后续条目引用前面条目
            |-item_type可选sftw/tool/script: 指定引用条目类型
            |-item_name为选定类型下属的“条目”
            |-keyword为选定“条目”下的关键词: 可选platform/name/version/local_path/symbol_excu
        4.tool条目下软件的一般安装路径:{vpkg_tool_root}/<name>/<version>
            |-下载文件为“单个其他文件”: 直接下载后移动到“安装路径”
            |-下载文件为“单个可执行文件”: 直接下载后移动到“安装路径”
            |-下载文件为“单个压缩包文件”: 下载后解压->找到解压文件夹下“包含非单个文件夹”的层级->将该层级的所有文件移动到“安装路径”
            |-err->(原生支持困难,需要借助7z工具)下载文件为“分卷压缩包文件”: 下载后解压->找到解压文件夹下“包含非单个文件夹”的层级->将该层级的所有文件移动到“安装路径”
        5.tool条目输入规范
            |-install关键词下的“分卷压缩包”必须放在“紧邻”的位置，不允许间隔放置
            |-env_arg关键词下的“统一变量”必须放在“紧邻”的位置，不允许间隔放置