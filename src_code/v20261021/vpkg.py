# lastEdit=>2026.10.13-23:24
# lastEdit=>2026.09.26-22:10
# lastEdit=>2026.09.17-22:00
# lastEdit=>2026.04.28-14:00
# lastEdit=>2026.04.28-13:00
# lastEdit=>2026.04.28-12:00
# lastEdit=>2026.04.28-11:05
# lastEdit=>2026.04.18-23:00
# lastEdit=>2026.04.16-22:38
# creat:2026.04.16
# aut: vgtxc
# ver: src#20260428


# ================= 颜色与日志打印封装 =================

def log_info(msg):
    print(f'[green]{msg}[/green]')

def log_warn(msg):
    print(f'[blue]{msg}[/blue]')

def log_erro(msg):
    print(f'[red]{msg}[/red]')

# ================= 核心功能函数 =================
# ================= 00.初始化 =================
def init_program():
    global vpkg_root
    global vpkg_config_file
    global vpkg_root_tree
    global vpkg_config_symbol
    global vpkg_info
    global vpkg_info_kwOrder
    global vpkg_sftw
    global vpkg_sftw_toolFmt
    global vpkg_sftw_scriptFmt
    global vpkg_sftw_tool_kwOrder
    global vpkg_sftw_script_kwOrder
    global vpkg_sftw_tool_basic
    global vpkg_placeHolder
    global vpkg_cmd
    global vpkg_zip_ext
    script_path = os.path.abspath(__file__)
    vpkg_root = os.path.dirname(script_path)
    vpkg_root = vpkg_root.replace("\\","/")
    vpkg_config_file = vpkg_root+"/vpkg_config.txt"
    vpkg_config_symbol = (
        "info->sftw", "info=>sftw",
        "info->tool", "info=>tool",
        "info->script", "info=>script",
    )
    vpkg_info = {
        "platform": str(),
        "name": str(),
        "version": str(),
        "website": str(),
        "autor": str(),
        "publish": str(),
        "description": str(),
    }
    vpkg_info_kwOrder = (
        "platform",
        "name",
        "version",
        "website",
        "autor",
        "publish",
        "description",
    )
    vpkg_sftw = {
        "tool": dict(),
        "script": dict(),
    }
    vpkg_sftw_toolFmt = {
        "platform": str(),
        "name": str(),
        "version": str(),
        "websit": str(),
        "local_path": str(),
        "symbol_excu": str(),
        "install": str(),
        "env_arg": str(),
        "install_statu": bool(),    # 由软件判断赋值, 不通过配置文件获取
    }
    vpkg_sftw_scriptFmt = {
        "platform": str(),
        "name": str(),
        "version": str(),
        "websit": str(),
        "local_path": str(),
        "content": str(),
        "install_statu": bool(),    # 由软件判断赋值, 不通过配置文件获取
    }
    vpkg_sftw_tool_kwOrder = (
        "platform",
        "name",
        "version",
        "website",
        "local_path",
        "symbol_excu",
        "install",
        "env_arg",
    )
    vpkg_sftw_script_kwOrder = (
        "platform",
        "name",
        "version",
        "website",
        "local_path",
        "content",
    )
    vpkg_sftw_tool_basic = (    # 必须是单压缩包文件
        "a7z",
        "aria2",
    )
    vpkg_placeHolder = "ugv"
    vpkg_cmd = (
        "help",
        "list",
        "install",
        "remove",
        "shell",
    )
    vpkg_root_tree = {
        "root_system": "{vpkg_root}/{platform}",
        "root_tool": "{vpkg_root}/{platform}/tool",
        "root_script": "{vpkg_root}/{platform}/script",
        "root_cache" : "{vpkg_root}/{platform}/cache",
    }
    vpkg_zip_ext = {
        "single_file": (".7z",".zip",".rar",),
        "multi_7z": (".7z.001",".7z.002",".7z.003",".7z.004",".7z.005",".7z.006",),
        "multi_zip": (".zip.001",".zip.002",".zip.003",".zip.004",".zip.005",".zip.006",),
        "multi_rar": (".part001.rar",".part002.rar",".part003.rar",".part004.rar",".part005.rar",".part006.rar",),
        "default": (
            ".7z",".zip",".rar",
            ".7z.001",
            ".zip.001",
            ".part001.rar",
        ),
        "filter": (
            ".7z",".zip",".rar",
            ".7z.001",".7z.002",".7z.003",".7z.004",".7z.005",".7z.006",
            ".zip.001",".zip.002",".zip.003",".zip.004",".zip.005",".zip.006",
            ".part001.rar",".part002.rar",".part003.rar",".part004.rar",".part005.rar",".part006.rar",
        ),
    }
    return vpkg_placeHolder

# ================= 01.配置解析 =================
def extra_config():
    # 条目匹配
    def _item_match():
        with open(vpkg_config_file,"r",encoding="utf8") as f:
            config_file_content = f.read()
        config_file_content = re.sub(r"#.*$","",config_file_content,flags=re.MULTILINE)
        config_file_content = config_file_content.replace(r"{vpkg_root}",vpkg_root)
        config_file_content = config_file_content.split("\n")
        config_file_content = [idx for idx in config_file_content if idx not in ["","\t"," "*4," "*8," "*12," "*16]]
        config_file_splitIdx = [idx for idx in range(len(config_file_content)) if (config_file_content[idx] in vpkg_config_symbol) or idx==len(config_file_content)]
        config_file_splitIdx.append(len(config_file_content))
        for idx in range(len(config_file_splitIdx)-1):
            tmp_split_part = config_file_content[config_file_splitIdx[idx]:config_file_splitIdx[idx+1]]
            tmp_split_part_string = "\n".join(tmp_split_part)
            if tmp_split_part[0] in ["info->sftw","info=>sftw"]:
                tmp_match_pattern = (
                    "info->sftw\n",
                    " "*4+"platform:(?P<platform>.*)\n",
                    " "*4+"name:(?P<name>.*)\n",
                    " "*4+"version:(?P<version>.*)\n",
                    " "*4+"website:(?P<website>.*)\n",
                    " "*4+"autor:(?P<autor>.*)\n",
                    " "*4+"publish:(?P<publish>.*)\n",
                    " "*4+"description:(?P<description>.*)",
                )
                tmp_match_result = re.match(r"".join(tmp_match_pattern),tmp_split_part_string)
                if tmp_match_result==None:
                    tmp_match_result = re.match(r"".join(tmp_match_pattern).replace("info->sftw","info=>sftw"),tmp_split_part_string)
                if tmp_match_result==None:
                    log_erro("erro->func:<extra_config>...config file “sftw” syntax panic!!!")
                    log_erro("...source config_file part as follow...")
                    log_warn(tmp_split_part_string)
                    log_erro("...source config_file part over...")
                    break
                for idx1 in vpkg_info_kwOrder:
                    vpkg_info[idx1] = tmp_match_result.group(idx1).strip()
                continue
            if tmp_split_part[0] in ["info->tool","info=>tool"]:
                tmp_match_pattern = (
                    "info->tool\n",
                    " "*4+"platform:(?P<platform>.*)\n",
                    " "*4+"name:(?P<name>.*)\n",
                    " "*4+"version:(?P<version>.*)\n",
                    " "*4+"website:(?P<website>.*)\n",
                    " "*4+"local_path:(?P<local_path>.*)\n",
                    " "*4+"symbol_excu:(?P<symbol_excu>.*)\n",
                    " "*4+"init->install(?P<install>.*)over->install\n",
                    " "*4+"init->env_arg(?P<env_arg>.*)over->env_arg",
                )
                tmp_match_result = re.match(r"".join(tmp_match_pattern),tmp_split_part_string,re.S)
                if tmp_match_result==None:
                    tmp_match_result = re.match(r"".join(tmp_match_pattern).replace("info->tool","info=>tool"),tmp_split_part_string)
                if tmp_match_result==None:
                    log_erro("erro->func:<extra_config>...config file “tool” syntax panic!!!")
                    log_erro("...source config_file part as follow...")
                    log_warn(tmp_split_part_string)
                    log_erro("...source config_file part over...")
                    continue
                tmp_tool_platform =  tmp_match_result.group("platform").strip()
                tmp_tool_name =  tmp_match_result.group("name").strip()
                tmp_tool_version =  tmp_match_result.group("version").strip()
                tmp_tool_website =  tmp_match_result.group("website").strip()
                tmp_tool_local_path = tmp_match_result.group("local_path").strip()
                tmp_tool_symbol_excu = tmp_match_result.group("symbol_excu").strip()
                tmp_tool_install =  tmp_match_result.group("install").split("\n")
                tmp_tool_env_arg =  tmp_match_result.group("env_arg").split("\n")
                if tmp_tool_platform!=vpkg_info["platform"]:
                    log_info("info->“{tool_name}”...“{platformA}”...not match system platform...“{platformB}”!!!".format(tool_name=tmp_tool_name,platformA=tmp_tool_platform,platformB=vpkg_info["platform"]))
                    continue
                tmp_tool_install_dict = dict()
                tmp_tool_env_arg_dict = dict()
                for idx1 in tmp_tool_install:
                    tmp_install_line = idx1.strip()
                    if not tmp_install_line:
                        continue
                    tmp_install_line = tmp_install_line.split("=")
                    tmp_install_path = tmp_install_line[0].strip()
                    tmp_install_url = tmp_install_line[1].strip()
                    if tmp_install_path not in tmp_tool_install_dict.keys():
                        tmp_tool_install_dict[tmp_install_path] = [tmp_install_url]
                        continue
                    tmp_tool_install_dict[tmp_install_path].append(tmp_install_url)
                for idx1 in tmp_tool_env_arg:
                    tmp_env_arg_line = idx1.strip()
                    if not tmp_env_arg_line:
                        continue
                    tmp_env_arg_line = tmp_env_arg_line.split("=")
                    tmp_env_arg_name = tmp_env_arg_line[0].strip()
                    tmp_env_arg_value = tmp_env_arg_line[1].strip()
                    if tmp_env_arg_name not in tmp_tool_env_arg_dict.keys():
                        tmp_tool_env_arg_dict[tmp_env_arg_name] = [tmp_env_arg_value]
                        continue
                    tmp_tool_env_arg_dict[tmp_env_arg_name].append(tmp_env_arg_value)
                vpkg_sftw["tool"][tmp_tool_name] = {
                    "platform": tmp_tool_platform,
                    "name": tmp_tool_name,
                    "version": tmp_tool_version,
                    "website": tmp_tool_website,
                    "local_path": tmp_tool_local_path,
                    "symbol_excu": tmp_tool_symbol_excu,
                    "install": tmp_tool_install_dict,
                    "env_arg": tmp_tool_env_arg_dict,
                }
            if tmp_split_part[0] in ["info->script","info=>script"]:
                tmp_match_pattern = (
                    "info->script\n",
                    " "*4+"platform:(?P<platform>.*)\n",
                    " "*4+"name:(?P<name>.*)\n",
                    " "*4+"version:(?P<version>.*)\n",
                    " "*4+"website:(?P<website>.*)\n",
                    " "*4+"local_path:(?P<local_path>.*)\n",
                    " "*4+"init->content(?P<content>.*)over->content",
                )
                tmp_match_result = re.match(r"".join(tmp_match_pattern),tmp_split_part_string,re.S)
                if tmp_match_result==None:
                    tmp_match_result = re.match(r"".join(tmp_match_pattern).replace("info->script","info=>script"),tmp_split_part_string)
                if tmp_match_result==None:
                    log_erro("erro->func:<extra_config>...config file “tool” syntax panic!!!")
                    log_erro("...source config_file part as follow...")
                    log_warn(tmp_split_part_string)
                    log_erro("...source config_file part over...")
                    continue
                tmp_script_platform =  tmp_match_result.group("platform").strip()
                tmp_script_name = tmp_match_result.group("name").strip()
                tmp_script_version = tmp_match_result.group("version").strip()
                tmp_script_website = tmp_match_result.group("website").strip()
                tmp_script_local_path = tmp_match_result.group("local_path").strip()
                tmp_script_content = tmp_match_result.group("content").split("\n")
                if tmp_script_platform!=vpkg_info["platform"]:
                    log_info("info->“{script_name}”...“{platformA}”...not match system platform...“{platformB}”!!!".format(script_name=tmp_script_name,platformA=tmp_script_platform,platformB=vpkg_info["platform"]))
                    continue
                tmp_script_content_string = str()
                for idx1 in tmp_script_content:
                    if not idx1:
                        continue
                    tmp_script_content_string += idx1[8:]+"\n"
                vpkg_sftw["script"][tmp_script_name] = {
                    "platform": tmp_script_platform,
                    "name": tmp_script_name,
                    "version": tmp_script_version,
                    "website": tmp_script_website,
                    "local_path": tmp_script_local_path,
                    "content": tmp_script_content_string,
                }
                continue
        return vpkg_placeHolder
    # 自引用解引用
    def _item_extra():
        for tool_name in vpkg_sftw["tool"].keys():
            tmp_tool_platform = vpkg_sftw["tool"][tool_name]["platform"]
            tmp_tool_name = vpkg_sftw["tool"][tool_name]["name"]
            tmp_tool_version = vpkg_sftw["tool"][tool_name]["version"]
            tmp_tool_website = vpkg_sftw["tool"][tool_name]["website"]
            tmp_tool_local_path = vpkg_sftw["tool"][tool_name]["local_path"]
            tmp_tool_symbol_excu = vpkg_sftw["tool"][tool_name]["symbol_excu"]
            tmp_tool_install_dict = vpkg_sftw["tool"][tool_name]["install"]
            tmp_tool_env_arg_dict = vpkg_sftw["tool"][tool_name]["env_arg"]
            # local_path解引用
            tmp_tool_local_path = tmp_tool_local_path.replace("<platform>",tmp_tool_platform)
            tmp_tool_local_path = tmp_tool_local_path.replace("<name>",tmp_tool_name)
            tmp_tool_local_path = tmp_tool_local_path.replace("<version>",tmp_tool_version)
            # symbol_excu解引用
            tmp_tool_symbol_excu = tmp_tool_symbol_excu.replace("<platform>",tmp_tool_platform)
            tmp_tool_symbol_excu = tmp_tool_symbol_excu.replace("<name>",tmp_tool_name)
            tmp_tool_symbol_excu = tmp_tool_symbol_excu.replace("<version>",tmp_tool_version)
            tmp_tool_symbol_excu = tmp_tool_symbol_excu.replace("<local_path>",tmp_tool_local_path)
            vpkg_sftw["tool"][tool_name]["local_path"] = tmp_tool_local_path
            vpkg_sftw["tool"][tool_name]["symbol_excu"] = tmp_tool_symbol_excu
            # install解引用
            tmp_tool_install_dict_new = dict()
            for idx1 in tmp_tool_install_dict.keys():
                tmp_key = idx1
                tmp_val = tmp_tool_install_dict[idx1]
                tmp_key = tmp_key.replace("<platform>",tmp_tool_platform)
                tmp_key = tmp_key.replace("<name>",tmp_tool_name)
                tmp_key = tmp_key.replace("<version>",tmp_tool_version)
                tmp_key = tmp_key.replace("<website>",tmp_tool_version)
                tmp_key = tmp_key.replace("<local_path>",tmp_tool_local_path)
                tmp_key = tmp_key.replace("<symbol_excu>",tmp_tool_local_path)
                tmp_new_key = tmp_key
                tmp_new_val = list()
                for idx2 in range(len(tmp_val)):
                    tmp_val_elem = tmp_val[idx2]
                    tmp_val_elem = tmp_val_elem.replace("<platform>",tmp_tool_platform)
                    tmp_val_elem = tmp_val_elem.replace("<name>",tmp_tool_name)
                    tmp_val_elem = tmp_val_elem.replace("<version>",tmp_tool_version)
                    tmp_val_elem = tmp_val_elem.replace("<website>",tmp_tool_version)
                    tmp_val_elem = tmp_val_elem.replace("<local_path>",tmp_tool_local_path)
                    tmp_val_elem = tmp_val_elem.replace("<symbol_excu>",tmp_tool_local_path)
                    tmp_new_val.append(tmp_val_elem)
                tmp_tool_install_dict_new[tmp_new_key] = tmp_new_val
            # env_arg解引用
            tmp_tool_env_arg_dict_new = dict()
            for idx1 in tmp_tool_env_arg_dict.keys():
                tmp_key = idx1
                tmp_val = tmp_tool_env_arg_dict[idx1]
                tmp_key = tmp_key.replace("<platform>",tmp_tool_platform)
                tmp_key = tmp_key.replace("<name>",tmp_tool_name)
                tmp_key = tmp_key.replace("<version>",tmp_tool_version)
                tmp_key = tmp_key.replace("<website>",tmp_tool_version)
                tmp_key = tmp_key.replace("<local_path>",tmp_tool_local_path)
                tmp_key = tmp_key.replace("<symbol_excu>",tmp_tool_local_path)
                tmp_new_key = tmp_key
                tmp_new_val = list()
                for idx2 in range(len(tmp_val)):
                    tmp_val_elem = tmp_val[idx2]
                    tmp_val_elem = tmp_val_elem.replace("<platform>",tmp_tool_platform)
                    tmp_val_elem = tmp_val_elem.replace("<name>",tmp_tool_name)
                    tmp_val_elem = tmp_val_elem.replace("<version>",tmp_tool_version)
                    tmp_val_elem = tmp_val_elem.replace("<website>",tmp_tool_version)
                    tmp_val_elem = tmp_val_elem.replace("<local_path>",tmp_tool_local_path)
                    tmp_val_elem = tmp_val_elem.replace("<symbol_excu>",tmp_tool_local_path)
                    tmp_new_val.append(tmp_val_elem)
                tmp_tool_env_arg_dict_new[tmp_new_key] = tmp_new_val
            vpkg_sftw["tool"][tool_name]["install"] = tmp_tool_install_dict_new
            vpkg_sftw["tool"][tool_name]["env_arg"] = tmp_tool_env_arg_dict_new
        # script条目解引用
        for script_name in vpkg_sftw["script"].keys():
            tmp_script_platform = vpkg_sftw["script"][script_name]["platform"]
            tmp_script_name = vpkg_sftw["script"][script_name]["name"]
            tmp_script_version = vpkg_sftw["script"][script_name]["version"]
            tmp_script_website = vpkg_sftw["script"][script_name]["website"]
            tmp_script_local_path = vpkg_sftw["script"][script_name]["local_path"]
            tmp_script_content = vpkg_sftw["script"][script_name]["content"]
            tmp_script_local_path = tmp_script_local_path.replace("<platform>",tmp_script_platform)
            tmp_script_local_path = tmp_script_local_path.replace("<name>",tmp_script_platform)
            tmp_script_local_path = tmp_script_local_path.replace("<version>",tmp_script_platform)
            vpkg_sftw["script"][script_name]["local_path"] = tmp_script_local_path
        # 检测必要的文件目录,不存在则创建
        for idx in vpkg_root_tree.keys():
            necessary_dir = vpkg_root_tree[idx].format(vpkg_root=vpkg_root,platform=vpkg_info["platform"])
            vpkg_root_tree[idx] = necessary_dir
            if not os.path.exists(necessary_dir):
                os.mkdir(necessary_dir)
                log_warn("info->creat dir...>%s<"%(necessary_dir))
        # 检测软件安装状态
        for idx in vpkg_sftw["tool"].keys():
            vpkg_sftw["tool"][idx]["install_statu"] = os.path.exists(vpkg_sftw["tool"][idx]["symbol_excu"])
        return vpkg_placeHolder
    # 配置文件判断
    if os.path.exists(vpkg_config_file)==False:
        log_warn("warn->config file miss...>%s<"%(vpkg_config_file))
        _item_extra()
        return vpkg_placeHolder
    _item_match()
    _item_extra()
    return vpkg_placeHolder

# ================= 02.命令解析 =================
def extra_command():
    def _cheak_sftw_statu():    # 检测软件安装状态
        for idx in vpkg_sftw["tool"].keys():
            vpkg_sftw["tool"][idx]["install_statu"] = os.path.exists(vpkg_sftw["tool"][idx]["symbol_excu"])
    def _check_basic_sftw_statu():
        sftw_statu = False
        for idx in vpkg_sftw_tool_basic:
            install_statu = vpkg_sftw["tool"][idx]["install_statu"]
            if install_statu == False:
                sftw_statu = False
                log_erro("erro->lack of basic sftw...>%s<"%(idx))
        return sftw_statu
    def _get_cli_arg():     # 获取命令行命令
        sys_argv = sys.argv
        if len(sys_argv)==1:
            return (vpkg_placeHolder,list())
        return (sys_argv[1],sys_argv[2:])
    def _clean_dir(aim_path):     # 清除临时文件夹
        shutil.rmtree(aim_path)
        os.mkdir(aim_path)
        log_warn("info->clean the dir...>%s<"%(aim_path))
    def _cmd_help(cmd_valu):    # 命令_帮助
        log_warn("info->vpkg sftw info start!!!")
        for idx in vpkg_info.keys():
            log_info("\t%-12s->\t%s" % (idx, vpkg_info[idx]))
        log_warn("info->vpkg usage...>vpkg \\[command] \\[argument]<")
        for idx in vpkg_cmd:
            log_info("\tsupport command: {cmd}".format(cmd=idx))
        log_warn("info->vpkg sftw info end!!!")
        return vpkg_placeHolder
    def _cmd_list(cmd_valu):    # 命令_列出软件
        log_warn("info->list software install status!!!")
        log_info("\t%-15s->%-10s"%("name","install_status"))
        for idx in vpkg_sftw["tool"].keys():
            tmp_tool_name = idx
            tmp_tool_install_statu = vpkg_sftw["tool"][idx]["install_statu"]
            if tmp_tool_install_statu == True:
                log_info("\t%-15s->%-10s"%(tmp_tool_name,tmp_tool_install_statu))
                continue
            log_erro("\t%-15s->%-10s"%(tmp_tool_name,tmp_tool_install_statu))
    def _cmd_shell(cmd_valu):   # 创建临时运行环境
        shell_var = os.environ.copy()
        env_var = dict()
        for idx in vpkg_sftw["tool"].keys():    # 系统环境变量, vpkg环境变量拼接成同一个列表
            tool_name = idx
            tool_install_statu = vpkg_sftw["tool"][tool_name]["install_statu"]
            tool_env_arg = vpkg_sftw["tool"][tool_name]["env_arg"]
            if tool_install_statu==True:
                for idx1 in tool_env_arg.keys():
                    if idx1 not in env_var.keys():
                        env_var[idx1] = tool_env_arg[idx1]
                        continue
                    env_var[idx1] += tool_env_arg[idx1]
        for idx in env_var.keys():  # 系统环境变量, vpkg环境变量拼接成字符串
            env_name = idx.upper()
            env_valu = str()
            old_valu = str()
            if env_name in shell_var.keys():
                old_valu = shell_var[env_name]
            for idx1 in env_var[idx]:
                env_valu += idx1+";"
            if old_valu:
                env_valu = ("%s%s"%(old_valu,env_valu)).replace(";;",";")
            shell_var[env_name] = env_valu
        log_info("info->reg the env arg...")
        # bat_file_path = os.path.join(vpkg_root_tree["root_script"],"vpkg_shell.bat").replace("\\","/")
        # bat_file_content = [f"set {k}={v}" for k, v in shell_var.items()]
        # bat_file_string = "start cmd /k title vpkg_shell && prompt (vpkg) $P$G && echo vpkg shell ready."
        # for idx in bat_file_content:
        #     bat_file_string += " && %s"%(idx)
        # with open(bat_file_path,"w") as f:
        #     f.write(bat_file_string)
        # print(bat_file_path)
        # os.system(bat_file_string)
    def _cmd_install(cmd_valu): # 命令_安装软件
        def _get_file_and_dir(aim_path):
            file_list = list()
            dir_list = list()
            for idx in os.scandir(aim_path):
                if idx.is_file():
                    file_list.append(idx.path)
                if idx.is_dir():
                    dir_list.append(idx.path)
            return (file_list,dir_list)
        def _get_differ_item(listA,listB):
            differ_list = list()
            for item in listB:
                if item not in listA:
                    differ_list.append(item)
            return differ_list
        def _get_stop_dir(aim_path):
            current = aim_path
            while True:
                entries = os.listdir(current)
                # 过滤掉隐藏文件（按需保留/删除这一行）
                entries = [e for e in entries if not e.startswith('.')]
                # 子目录列表
                subdirs = [e for e in entries if os.path.isdir(os.path.join(current, e))]
                # 停止条件：不是「只有一个子目录且没有其他内容」
                if len(entries) != 1 or len(subdirs) != 1:
                    return current
                # 继续向下
                current = os.path.join(current, subdirs[0])
        # def _normal_install(path_cache,path_install,download_url_list):
        def _install_sftw(tool_name):
            _cheak_sftw_statu()
            cache_dir = vpkg_root_tree["root_cache"]        # 缓存目录
            extra_dir = cache_dir+"/extra_dir"              # 解压目录
            unzip_cmd_tool = vpkg_sftw["tool"]["a7z"]["symbol_excu"]    # 二进制解压工具路径
            unzip_cmd_fmt = unzip_cmd_tool+" x {archive_file} -o%s -y"%(extra_dir)    # 解压命令
            down_cmd_tool = vpkg_sftw["tool"]["aria2"]["symbol_excu"]      # 二进制下载工具路径
            down_cmd_fmt = down_cmd_tool+" {url_link} -d {down_dir} --allow-overwrite=true "
            _clean_dir(cache_dir)                         # 清空缓存目录
            cache_init_file, cache_init_dir = _get_file_and_dir(cache_dir) # 扫描文件夹和文件夹
            # (01)逐项下载文件
            for install_item in vpkg_sftw["tool"][tool_name]["install"].keys():
                install_dir = install_item
                download_url_list = vpkg_sftw["tool"][tool_name]["install"][install_item]
                os.makedirs(install_dir,exist_ok=True) # 创建目录树
                _clean_dir(install_dir)         # 清空目标安装目录
                for url in download_url_list:   # 下载文件到缓存目录
                    down_cmd = down_cmd_fmt.format(down_dir=cache_dir,url_link=url)
                    log_info("info->running command...\n\t%s"%(down_cmd))
                    os.system(down_cmd)
                cache_over_file, _ = _get_file_and_dir(cache_dir)
                download_file_list = _get_differ_item(cache_init_file,cache_over_file)
                pack_file = str()
                move_file = list()
                for idx in download_file_list:  # 判断文件类型并处理
                    file = os.path.split(idx)[1]
                    file_name, file_ext = os.path.splitext(file)
                    if file_ext in vpkg_zip_ext["default"]:     # 压缩包文件
                        pack_file = idx
                    if file_ext in vpkg_zip_ext["filter"]:
                        continue
                    move_file.append(idx)
                if pack_file:
                    file = os.path.split(idx)[1]
                    file_name, file_ext = os.path.splitext(file)
                    unzip_cmd = unzip_cmd_fmt.format(archive_file=idx,out_dir=cache_dir)
                    log_info("info->running command...\n\t%s"%(unzip_cmd))
                    os.system(unzip_cmd)
                    extra_dir = _get_stop_dir(extra_dir)
                    if os.path.exists(install_dir):
                        shutil.rmtree(install_dir)
                    os.rename(extra_dir,install_dir)
                for idx in move_file:
                    old_file = idx
                    file = os.path.split(idx)[1]
                    new_file = os.path.join(install_dir,file)
                    os.rename(old_file,new_file)
            log_info("info->sucess install...>%s<"%(tool_name))
        def _run(tool_name):
            log_info("info->cheak the repo for aim sftw...")
            if not tool_name:
                log_erro("erro->command “install” argu is empty...")
                return vpkg_placeHolder
            if tool_name not in vpkg_sftw["tool"].keys():   # 检测软件是否存在软件库中
                platform = vpkg_info["platform"]
                repo = vpkg_config_file
                tool_name = tool_name
                log_erro("erro->platform...>{0}<...\n\tthe repo...>{1}<...\n\tnot contain...>{2}<".format(platform,repo,tool_name))
                return vpkg_placeHolder
            log_info("info->check the basic sftw...")
            if _check_basic_sftw_statu == False:
                log_erro("erro->lack of basic sftw...>%s<"%(vpkg_sftw_tool_basic))
                return vpkg_placeHolder
            tool_statu = vpkg_sftw["tool"][tool_name]["install_statu"]
            if tool_statu == True:
                log_info("info->the sftw >%s< already install!!!"%(tool_name))
                return vpkg_placeHolder
            _install_sftw(tool_name)
            # ==========================软件安装: 特殊处理================================
            if tool_name == "python":
                log_info("warn->install python pip...")
                path_install = list(vpkg_sftw["tool"][tool_name]["install"].keys())[0]
                print(path_install)
                file_net_contorl = str()
                file_get_pip = str()
                file_python_excu = str()
                for idx in os.scandir(path_install):
                    file_path = idx.path
                    if file_path.endswith("._pth"):
                        file_net_contorl = file_path
                    if file_path.endswith("get-pip.py"):
                        file_get_pip = file_path
                    if file_path.endswith("python.exe"):
                        file_python_excu = file_path
                if file_net_contorl:
                    with open(file_net_contorl,"r") as f:
                        new_content = f.read()
                        new_content.replace("#import site","import site")
                    with open(file_net_contorl,"w") as f:
                        f.write(new_content)
                if file_net_contorl and file_get_pip and file_python_excu:
                    os.system("{python} {get_pip_script}".format(python=file_python_excu,get_pip_script=file_get_pip))
            if tool_name == "rust":
                rust_env_arg = vpkg_sftw["tool"][tool_name]["env_arg"]
                rustup_home = rust_env_arg["rustup_home"][0]
                cargo_home = rust_env_arg["cargo_home"][0]
                os.environ["rustup_home"] = rustup_home
                os.environ["cargo_home"] = cargo_home
                rustup_excu = vpkg_sftw["tool"][tool_name]["symbol_excu"]
                os.system(rustup_excu)            
            # ==========================软件安装: 特殊处理================================
            return vpkg_placeHolder
        tool_name = cmd_valu
        _run(tool_name)   
    def _cmd_remove(cmd_valu):  # 命令_卸载软件
        tool_name = cmd_valu
        install_path = vpkg_sftw["tool"][tool_name]["local_path"]
        if tool_name in vpkg_sftw_tool_basic:
            log_erro("erro->can not remove the basic sftw...>%s<"%(tool_name))
            return vpkg_placeHolder
        shutil.rmtree(install_path)
        log_warn("warn->success remove sftw...>%s<"%(tool_name))
    cmd_type,cmd_valu = _get_cli_arg()
    cmd_type = cmd_type
    if len(cmd_valu)>0:
        cmd_valu = cmd_valu[0]
    log_warn("warn->func extra_command: %s...%s"%(cmd_type,cmd_valu))
    if cmd_type not in vpkg_cmd:
        log_erro("erro->vpkg not support command...>%s<"%(cmd_type))
        return vpkg_placeHolder
    if cmd_type == "help":
        _cmd_help(cmd_valu)
    if cmd_type == "list":
        _cmd_list(cmd_valu)
    if cmd_type == "install":
        _cmd_install(cmd_valu)
    if cmd_type == "remove":
        _cmd_remove(cmd_valu)
    if cmd_type == "shell":
        _cmd_shell(cmd_valu)
    return vpkg_placeHolder
    
def main():
    init_program()
    log_info("info->vpkg local_path...>%s<"%(vpkg_root))
    log_info("info->vpkg config_file...>%s<"%(vpkg_config_file))
    extra_config()
    extra_command()
    print(vpkg_sftw["script"]["unproxy.bat"]["content"])

if __name__=="__main__":
    import os
    import sys
    import re
    import shutil
    import subprocess

    from rich import print

    # wget.download("https://example.com/file.zip", out="/downloads/")
    main()