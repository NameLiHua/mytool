#include "system_index.h"
#include "launcher.h"

struct CatalogEntry
{
    const wchar_t* id;
    const wchar_t* title;
    const wchar_t* aliases;
    const wchar_t* category;
    ResultKind kind;
    TargetType type;
    const wchar_t* target;
    const wchar_t* args;
    const wchar_t* iconPath;
    int priority;
};

static const CatalogEntry kCatalog[] = {
    // ---------------- 系统 ----------------
    { L"env", L"环境变量", L"环境;用户变量;系统变量;环境配置;编辑环境变量;环境设置;path;env;huanjing;hj", L"系统", ResultKind::Setting, TargetType::Rundll32, L"sysdm.cpl", L"", L"", 100 },
    { L"sysproperties", L"系统属性（高级）", L"高级系统设置;系统属性;性能选项;虚拟内存;启动和故障恢复;sysdm.cpl", L"系统", ResultKind::Setting, TargetType::Path, L"SystemPropertiesAdvanced.exe", L"", L"", 0 },
    { L"about", L"关于", L"关于;设备规格;电脑配置;电脑信息;windows 规格;winver;关于本机", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:about", L"", L"", 0 },
    { L"settings_home", L"Windows 设置", L"设置;系统设置;设置主页;windows settings;settings;控制面板设置", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:", L"", L"", 30 },
    { L"windows_update", L"Windows 更新", L"更新;系统更新;windows update;检查更新;更新和安全", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:windowsupdate", L"", L"", 0 },
    { L"notifications", L"通知和操作", L"通知;操作中心;通知设置;notifications", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:notifications", L"", L"", 0 },
    { L"clipboard", L"剪贴板", L"剪贴板;剪贴板历史;clipboard", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:clipboard", L"", L"", 0 },
    { L"multitasking", L"多任务", L"多任务;分屏;虚拟桌面;贴靠窗口;multitasking", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:multitasking", L"", L"", 0 },
    { L"storage", L"存储", L"存储;磁盘空间;存储感知;storage", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:storagesense", L"", L"", 0 },
    { L"optionalfeatures", L"可选功能", L"可选功能;添加功能;windows 功能;optional features", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:optionalfeatures", L"", L"", 0 },
    { L"recovery", L"恢复", L"恢复;重置此电脑;恢复选项;回退;recovery", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:recovery", L"", L"", 0 },
    { L"activation", L"激活", L"激活;产品密钥;windows 激活;activation", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:activation", L"", L"", 0 },
    { L"developers", L"开发者选项", L"开发者选项;开发人员模式;开发者;developers", L"系统", ResultKind::Setting, TargetType::Uri, L"ms-settings:developers", L"", L"", 0 },
    { L"sysprotection", L"系统保护", L"系统保护;系统还原;还原点;创建还原点;system protection", L"系统", ResultKind::Setting, TargetType::Path, L"SystemPropertiesProtection.exe", L"", L"", 0 },
    { L"taskmgr", L"任务管理器", L"任务管理器;进程;结束进程;启动项;task manager;taskmgr", L"系统", ResultKind::Tool, TargetType::Path, L"taskmgr.exe", L"", L"", 0 },
    { L"services", L"服务", L"服务;服务管理器;后台服务;services.msc;services", L"系统", ResultKind::Tool, TargetType::Path, L"services.msc", L"", L"", 0 },
    { L"devmgmt", L"设备管理器", L"设备管理器;驱动;驱动程序;硬件设备;device manager;devmgmt.msc", L"系统", ResultKind::Tool, TargetType::Path, L"devmgmt.msc", L"", L"", 0 },
    { L"diskmgmt", L"磁盘管理", L"磁盘管理;分区;卷;格式化;diskmgmt.msc", L"系统", ResultKind::Tool, TargetType::Path, L"diskmgmt.msc", L"", L"", 0 },
    { L"compmgmt", L"计算机管理", L"计算机管理;compmgmt.msc", L"系统", ResultKind::Tool, TargetType::Path, L"compmgmt.msc", L"", L"", 0 },
    { L"eventvwr", L"事件查看器", L"事件查看器;日志;系统日志;event viewer;eventvwr.msc", L"系统", ResultKind::Tool, TargetType::Path, L"eventvwr.msc", L"", L"", 0 },
    { L"msinfo", L"系统信息", L"系统信息;硬件信息;msinfo32;系统摘要", L"系统", ResultKind::Tool, TargetType::Path, L"msinfo32.exe", L"", L"", 0 },
    { L"regedit", L"注册表编辑器", L"注册表;注册表编辑器;regedit", L"系统", ResultKind::Tool, TargetType::Path, L"regedit.exe", L"", L"", 0 },
    { L"taskschd", L"任务计划程序", L"任务计划程序;计划任务;定时任务;taskschd.msc", L"系统", ResultKind::Tool, TargetType::Path, L"taskschd.msc", L"", L"", 0 },
    { L"gpedit", L"组策略", L"组策略;本地组策略;gpedit;gpedit.msc", L"系统", ResultKind::Tool, TargetType::Path, L"gpedit.msc", L"", L"", 0 },
    { L"msconfig", L"系统配置", L"系统配置;msconfig;启动配置;安全模式", L"系统", ResultKind::Tool, TargetType::Path, L"msconfig.exe", L"", L"", 0 },
    { L"resmon", L"资源监视器", L"资源监视器;性能监控;resmon", L"系统", ResultKind::Tool, TargetType::Path, L"resmon.exe", L"", L"", 0 },
    { L"perfmon", L"性能监视器", L"性能监视器;perfmon;性能", L"系统", ResultKind::Tool, TargetType::Path, L"perfmon.exe", L"", L"", 0 },
    { L"cleanmgr", L"磁盘清理", L"磁盘清理;清理磁盘;空间清理;cleanmgr", L"系统", ResultKind::Tool, TargetType::Path, L"cleanmgr.exe", L"", L"", 0 },
    { L"rstrui", L"系统还原", L"系统还原;恢复电脑;还原点;rstrui", L"系统", ResultKind::Tool, TargetType::Path, L"rstrui.exe", L"", L"", 0 },
    { L"explorer", L"文件资源管理器", L"文件资源管理器;资源管理器;此电脑;我的电脑;explorer;文件管理", L"系统", ResultKind::Tool, TargetType::Path, L"explorer.exe", L"", L"", 0 },

    // ---------------- 网络 ----------------
    { L"network", L"网络和 Internet", L"网络;网络和internet;网络设置;网络状态;internet", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-status", L"", L"", 0 },
    { L"wifi", L"WLAN", L"wlan;wifi;无线;无线网络;wi-fi", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-wifi", L"", L"", 0 },
    { L"ethernet", L"以太网", L"以太网;有线网络;本地连接;ethernet", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-ethernet", L"", L"", 0 },
    { L"proxy", L"代理", L"代理;代理服务器;系统代理;proxy", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-proxy", L"", L"", 0 },
    { L"vpn", L"VPN", L"vpn;虚拟专用网络", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-vpn", L"", L"", 0 },
    { L"dialup", L"拨号", L"拨号;宽带连接;拨号上网;dial-up", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-dialup", L"", L"", 0 },
    { L"airplane", L"飞行模式", L"飞行模式;飞行;airplane mode", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-airplanemode", L"", L"", 0 },
    { L"hotspot", L"移动热点", L"移动热点;热点;共享网络;mobile hotspot", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-mobilehotspot", L"", L"", 0 },
    { L"datausage", L"数据使用量", L"数据使用量;流量;data usage", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:datausage", L"", L"", 0 },
    { L"advancednet", L"高级网络设置", L"高级网络设置;网络高级设置;更改适配器选项;网络适配器", L"网络", ResultKind::Setting, TargetType::Uri, L"ms-settings:network-advancedsettings", L"", L"", 0 },
    { L"ncpa", L"网络连接", L"网络连接;网络适配器;网卡;适配器设置;ncpa.cpl;ncpa", L"网络", ResultKind::Setting, TargetType::Path, L"ncpa.cpl", L"", L"", 0 },
    { L"netcenter", L"网络和共享中心", L"网络和共享中心;共享中心;网络共享;network and sharing center", L"网络", ResultKind::Setting, TargetType::Path, L"control.exe", L"/name Microsoft.NetworkAndSharingCenter", L"", 10 },
    { L"inetcpl", L"Internet 选项", L"internet 选项;internet选项;连接;安全;隐私;inetcpl.cpl", L"网络", ResultKind::Setting, TargetType::Path, L"inetcpl.cpl", L"", L"", 0 },

    // ---------------- 显示与声音 ----------------
    { L"display", L"显示", L"显示;分辨率;屏幕;缩放;显示器;display", L"显示与声音", ResultKind::Setting, TargetType::Uri, L"ms-settings:display", L"", L"", 0 },
    { L"nightlight", L"夜间模式", L"夜间模式;夜灯;护眼;night light", L"显示与声音", ResultKind::Setting, TargetType::Uri, L"ms-settings:nightlight", L"", L"", 0 },
    { L"sound", L"声音设置", L"声音;音量;输出设备;输入设备;扬声器;sound", L"显示与声音", ResultKind::Setting, TargetType::Uri, L"ms-settings:sound", L"", L"", 0 },
    { L"soundclassic", L"声音（经典）", L"声音设备;播放设备;录制设备;音频设备;声音属性;mmsys.cpl", L"显示与声音", ResultKind::Setting, TargetType::Path, L"mmsys.cpl", L"", L"", 0 },
    { L"powersleep", L"电源和睡眠", L"电源和睡眠;睡眠;休眠;屏幕超时;电源设置;power", L"显示与声音", ResultKind::Setting, TargetType::Uri, L"ms-settings:powersleep", L"", L"", 0 },
    { L"powercfg", L"电源选项", L"电源选项;电源计划;高性能;平衡;powercfg.cpl", L"显示与声音", ResultKind::Setting, TargetType::Path, L"powercfg.cpl", L"", L"", 10 },
    { L"appsvolume", L"音量合成器", L"音量合成器;音量混音器;应用音量", L"显示与声音", ResultKind::Setting, TargetType::Uri, L"ms-settings:apps-volume", L"", L"", 0 },

    // ---------------- 个性化 ----------------
    { L"personalization", L"个性化", L"个性化;主题;桌面背景;personalization", L"个性化", ResultKind::Setting, TargetType::Uri, L"ms-settings:personalization", L"", L"", 0 },
    { L"background", L"背景", L"背景;壁纸;桌面背景;background", L"个性化", ResultKind::Setting, TargetType::Uri, L"ms-settings:personalization-background", L"", L"", 0 },
    { L"colors", L"颜色", L"颜色;主题色;强调色;深色模式;暗色模式;colors", L"个性化", ResultKind::Setting, TargetType::Uri, L"ms-settings:personalization-colors", L"", L"", 0 },
    { L"lockscreen", L"锁屏界面", L"锁屏;锁屏界面;锁屏壁纸;lockscreen", L"个性化", ResultKind::Setting, TargetType::Uri, L"ms-settings:lockscreen", L"", L"", 0 },
    { L"themes", L"主题", L"主题;桌面主题;themes", L"个性化", ResultKind::Setting, TargetType::Uri, L"ms-settings:themes", L"", L"", 0 },
    { L"taskbar", L"任务栏", L"任务栏;任务栏设置;taskbar", L"个性化", ResultKind::Setting, TargetType::Uri, L"ms-settings:taskbar", L"", L"", 0 },
    { L"startmenu_p", L"开始菜单", L"开始菜单;开始;start", L"个性化", ResultKind::Setting, TargetType::Uri, L"ms-settings:personalization-start", L"", L"", 0 },
    { L"fonts", L"字体", L"字体;字体管理;安装字体;fonts", L"个性化", ResultKind::Setting, TargetType::Uri, L"ms-settings:fonts", L"", L"", 0 },

    // ---------------- 账户 ----------------
    { L"accounts", L"账户信息", L"账户;你的信息;用户账户;账号;accounts;your info", L"账户", ResultKind::Setting, TargetType::Uri, L"ms-settings:yourinfo", L"", L"", 0 },
    { L"signin", L"登录选项", L"登录选项;密码;pin;windows hello;指纹;人脸;sign-in", L"账户", ResultKind::Setting, TargetType::Uri, L"ms-settings:signinoptions", L"", L"", 0 },
    { L"emailaccounts", L"电子邮件和账户", L"电子邮件和账户;邮箱账户;账户同步;email", L"账户", ResultKind::Setting, TargetType::Uri, L"ms-settings:emailandaccounts", L"", L"", 0 },
    { L"otherusers", L"其他用户", L"其他用户;家庭和其他用户;添加用户;新建用户;other users", L"账户", ResultKind::Setting, TargetType::Uri, L"ms-settings:otherusers", L"", L"", 0 },

    // ---------------- 时间与语言 ----------------
    { L"dateandtime", L"日期和时间", L"日期和时间;时间;日期;时区;date and time", L"时间与语言", ResultKind::Setting, TargetType::Uri, L"ms-settings:dateandtime", L"", L"", 0 },
    { L"region", L"区域", L"区域;区域格式;国家或地区;region", L"时间与语言", ResultKind::Setting, TargetType::Uri, L"ms-settings:regionformatting", L"", L"", 0 },
    { L"language", L"语言", L"语言;输入法;首选语言;键盘;输入法设置;language;keyboard", L"时间与语言", ResultKind::Setting, TargetType::Uri, L"ms-settings:keyboard", L"", L"", 0 },
    { L"speech", L"语音", L"语音;语音识别;语音设置;speech", L"时间与语言", ResultKind::Setting, TargetType::Uri, L"ms-settings:speech", L"", L"", 0 },
    { L"typing", L"输入", L"输入;打字;拼写检查;文本建议;typing", L"时间与语言", ResultKind::Setting, TargetType::Uri, L"ms-settings:typing", L"", L"", 0 },

    // ---------------- 应用 ----------------
    { L"appsfeatures", L"应用和功能", L"应用和功能;已安装应用;卸载应用;管理应用;apps features", L"应用", ResultKind::Setting, TargetType::Uri, L"ms-settings:appsfeatures", L"", L"", 0 },
    { L"defaultapps", L"默认应用", L"默认应用;默认浏览器;默认程序;文件关联;default apps", L"应用", ResultKind::Setting, TargetType::Uri, L"ms-settings:defaultapps", L"", L"", 0 },
    { L"startupapps", L"启动应用", L"启动应用;开机启动;启动项;开机自启;startup apps", L"应用", ResultKind::Setting, TargetType::Uri, L"ms-settings:startupapps", L"", L"", 0 },
    { L"appwiz", L"卸载程序", L"卸载程序;程序和功能;卸载软件;控制面板程序;appwiz.cpl", L"应用", ResultKind::Setting, TargetType::Path, L"appwiz.cpl", L"", L"", 0 },
    { L"videoplayback", L"视频播放", L"视频播放;视频设置;videoplayback", L"应用", ResultKind::Setting, TargetType::Uri, L"ms-settings:videoplayback", L"", L"", 0 },

    // ---------------- 隐私与安全 ----------------
    { L"privacy", L"隐私", L"隐私;隐私设置;隐私选项;privacy", L"隐私与安全", ResultKind::Setting, TargetType::Uri, L"ms-settings:privacy", L"", L"", 0 },
    { L"location", L"位置", L"位置;定位;位置服务;location", L"隐私与安全", ResultKind::Setting, TargetType::Uri, L"ms-settings:privacy-location", L"", L"", 0 },
    { L"camera", L"相机权限", L"相机;摄像头;相机权限;camera", L"隐私与安全", ResultKind::Setting, TargetType::Uri, L"ms-settings:privacy-webcam", L"", L"", 0 },
    { L"microphone", L"麦克风", L"麦克风;话筒;麦克风权限;microphone", L"隐私与安全", ResultKind::Setting, TargetType::Uri, L"ms-settings:privacy-microphone", L"", L"", 0 },
    { L"feedback", L"诊断和反馈", L"诊断和反馈;反馈;诊断数据;feedback", L"隐私与安全", ResultKind::Setting, TargetType::Uri, L"ms-settings:privacy-feedback", L"", L"", 0 },
    { L"windowsdefender", L"Windows 安全中心", L"windows 安全中心;安全中心;windows defender;defender;杀毒;防病毒;virus", L"隐私与安全", ResultKind::Setting, TargetType::Uri, L"ms-settings:windowsdefender", L"", L"", 0 },
    { L"firewall", L"Windows 防火墙", L"防火墙;windows 防火墙;firewall;firewall.cpl;入站规则;出站规则", L"隐私与安全", ResultKind::Setting, TargetType::Path, L"firewall.cpl", L"", L"", 0 },
    { L"wscui", L"安全与维护", L"安全与维护;操作中心;wscui.cpl", L"隐私与安全", ResultKind::Setting, TargetType::Path, L"wscui.cpl", L"", L"", 0 },

    // ---------------- 硬件 ----------------
    { L"bluetooth", L"蓝牙", L"蓝牙;蓝牙设置;添加蓝牙设备;bluetooth", L"硬件", ResultKind::Setting, TargetType::Uri, L"ms-settings:bluetooth", L"", L"", 0 },
    { L"printers", L"打印机和扫描仪", L"打印机;扫描仪;打印机和扫描仪;printers", L"硬件", ResultKind::Setting, TargetType::Uri, L"ms-settings:printers", L"", L"", 0 },
    { L"connecteddevices", L"已连接设备", L"已连接设备;设备;connected devices", L"硬件", ResultKind::Setting, TargetType::Uri, L"ms-settings:connecteddevices", L"", L"", 0 },
    { L"mousetouchpad", L"鼠标和触摸板", L"鼠标;触摸板;鼠标设置;鼠标指针;mousetouchpad", L"硬件", ResultKind::Setting, TargetType::Uri, L"ms-settings:mousetouchpad", L"", L"", 0 },
    { L"mouseclassic", L"鼠标属性", L"鼠标属性;鼠标速度;鼠标键;main.cpl;指针选项", L"硬件", ResultKind::Setting, TargetType::Path, L"main.cpl", L"", L"", 0 },
    { L"pen", L"笔和 Windows Ink", L"手写笔;windows ink;笔;pen", L"硬件", ResultKind::Setting, TargetType::Uri, L"ms-settings:pen", L"", L"", 0 },
    { L"joystick", L"游戏控制器", L"游戏控制器;手柄;游戏手柄;joy.cpl", L"硬件", ResultKind::Tool, TargetType::Path, L"joy.cpl", L"", L"", 0 },
    { L"bluetoothclassic", L"蓝牙设备（经典）", L"蓝牙设备;蓝牙属性;bthprops.cpl", L"硬件", ResultKind::Setting, TargetType::Path, L"bthprops.cpl", L"", L"", 0 },
    { L"autoplay", L"自动播放", L"自动播放;插入设备;autoplay", L"硬件", ResultKind::Setting, TargetType::Uri, L"ms-settings:autoplay", L"", L"", 0 },
    { L"usb", L"USB 设置", L"usb;usb设置;usb 设置", L"硬件", ResultKind::Setting, TargetType::Uri, L"ms-settings:usb", L"", L"", 0 },

    // ---------------- 文件夹 ----------------
    { L"startup_folder", L"启动文件夹", L"启动文件夹;开机启动文件夹;启动目录;启动项;启动;startup", L"文件夹", ResultKind::Tool, TargetType::Path, L"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs\\Startup", L"", L"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs\\Startup", 30 },
    { L"downloads", L"下载文件夹", L"下载;下载文件夹;下载目录;downloads", L"文件夹", ResultKind::Tool, TargetType::Path, L"%USERPROFILE%\\Downloads", L"", L"%USERPROFILE%\\Downloads", 0 },
    { L"documents", L"文档", L"文档;我的文档;文档文件夹;documents", L"文件夹", ResultKind::Tool, TargetType::Path, L"%USERPROFILE%\\Documents", L"", L"%USERPROFILE%\\Documents", 0 },
    { L"desktop_folder", L"桌面", L"桌面;桌面文件夹;desktop", L"文件夹", ResultKind::Tool, TargetType::Path, L"%USERPROFILE%\\Desktop", L"", L"%USERPROFILE%\\Desktop", 0 },
    { L"pictures", L"图片", L"图片;我的图片;图片文件夹;pictures", L"文件夹", ResultKind::Tool, TargetType::Path, L"%USERPROFILE%\\Pictures", L"", L"%USERPROFILE%\\Pictures", 0 },
    { L"recyclebin", L"回收站", L"回收站;垃圾桶;recycle bin", L"文件夹", ResultKind::Tool, TargetType::Shell, L"shell:RecycleBinFolder", L"", L"", 0 },
    { L"controlpanel", L"控制面板", L"控制面板;所有控制面板项;control panel;control", L"文件夹", ResultKind::Tool, TargetType::Path, L"control.exe", L"", L"", 0 },
    { L"userprofile", L"用户目录", L"用户目录;用户文件夹;主目录;userprofile;个人文件夹", L"文件夹", ResultKind::Tool, TargetType::Path, L"%USERPROFILE%", L"", L"%USERPROFILE%", 0 },
    { L"appdata", L"AppData", L"appdata;应用数据;程序数据;roaming", L"文件夹", ResultKind::Tool, TargetType::Path, L"%APPDATA%", L"", L"%APPDATA%", 0 },
    { L"localappdata", L"LocalAppData", L"localappdata;本地应用数据;本地数据", L"文件夹", ResultKind::Tool, TargetType::Path, L"%LOCALAPPDATA%", L"", L"%LOCALAPPDATA%", 0 },
    { L"temp_folder", L"临时文件夹", L"临时文件夹;临时目录;temp;tmp", L"文件夹", ResultKind::Tool, TargetType::Path, L"%TEMP%", L"", L"%TEMP%", 0 },
    { L"startmenu_folder", L"开始菜单文件夹", L"开始菜单;开始菜单文件夹;start menu;程序目录", L"文件夹", ResultKind::Tool, TargetType::Path, L"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs", L"", L"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs", 0 },

    // ---------------- 高级工具 ----------------
    { L"cmd", L"命令提示符", L"命令提示符;命令行;cmd;终端;命令窗口", L"高级工具", ResultKind::Tool, TargetType::Path, L"cmd.exe", L"", L"", 0 },
    { L"powershell", L"Windows PowerShell", L"powershell;ps;命令行;终端", L"高级工具", ResultKind::Tool, TargetType::Path, L"powershell.exe", L"", L"", 0 },
    { L"notepad", L"记事本", L"记事本;notepad;文本编辑器", L"高级工具", ResultKind::Tool, TargetType::Path, L"notepad.exe", L"", L"", 0 },
    { L"calc", L"计算器", L"计算器;calc;calculator", L"高级工具", ResultKind::Tool, TargetType::Path, L"calc.exe", L"", L"", 0 },
    { L"snippingtool", L"截图工具", L"截图工具;截图;snipping tool;snip", L"高级工具", ResultKind::Tool, TargetType::Path, L"snippingtool.exe", L"", L"", 0 },
    { L"mstsc", L"远程桌面连接", L"远程桌面连接;远程桌面;mstsc;远程连接", L"高级工具", ResultKind::Tool, TargetType::Path, L"mstsc.exe", L"", L"", 0 },
    { L"mspaint", L"画图", L"画图;画板;mspaint;paint", L"高级工具", ResultKind::Tool, TargetType::Path, L"mspaint.exe", L"", L"", 0 },
    { L"hosts", L"hosts 文件", L"hosts;hosts文件;域名解析;hosts 文件", L"高级工具", ResultKind::Tool, TargetType::Path, L"%SystemRoot%\\System32\\drivers\\etc\\hosts", L"", L"%SystemRoot%\\System32\\drivers\\etc\\hosts", 0 },
    { L"osk", L"屏幕键盘", L"屏幕键盘;虚拟键盘;osk", L"高级工具", ResultKind::Tool, TargetType::Path, L"osk.exe", L"", L"", 0 },
};

static std::wstring SettingsIconPath()
{
    std::wstring immersive = ExpandEnv(L"%SystemRoot%\\ImmersiveControlPanel\\SystemSettings.exe");
    if (FileExistsW(immersive)) return immersive;
    return ExpandEnv(L"%SystemRoot%\\System32\\shell32.dll");
}

static bool MsSettingsProtocolAvailable()
{
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, L"ms-settings\\shell\\open\\command", 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    RegCloseKey(k);
    return true;
}

static std::vector<std::wstring> SplitAliases(const wchar_t* aliases)
{
    std::vector<std::wstring> out;
    std::wstring s(aliases ? aliases : L"");
    size_t pos = 0;
    while (pos <= s.size())
    {
        size_t next = s.find(L';', pos);
        if (next == std::wstring::npos) next = s.size();
        std::wstring part = TrimW(s.substr(pos, next - pos));
        if (!part.empty()) out.push_back(part);
        if (next == s.size()) break;
        pos = next + 1;
    }
    return out;
}

void SystemIndex::Init()
{
    _entries.clear();
    const bool uriOk = MsSettingsProtocolAvailable();
    std::wstring settingsIcon = SettingsIconPath();

    for (const auto& c : kCatalog)
    {
        if (c.type == TargetType::Uri && !uriOk) continue;

        Entry e;
        e.id = c.id;
        e.title = c.title;
        e.category = c.category;
        e.kind = c.kind;
        e.targetType = c.type;
        e.priority = c.priority;

        bool valid = true;
        switch (c.type)
        {
            case TargetType::Uri:
                e.target = c.target;
                e.iconPath = settingsIcon;
                break;
            case TargetType::Shell:
                e.target = c.target;
                e.iconPath.clear();
                break;
            case TargetType::Rundll32:
            {
                std::wstring resolved;
                if (!ResolveSystemTarget(c.target, resolved)) { valid = false; break; }
                std::wstring rundll;
                ResolveSystemTarget(L"rundll32.exe", rundll);
                e.targetType = TargetType::Rundll32;
                e.target = rundll.empty() ? L"rundll32.exe" : rundll;
                e.args = L"\"" + resolved + L"\",EditEnvironmentVariables";
                e.iconPath = c.iconPath[0] ? ExpandEnv(c.iconPath) : resolved;
                break;
            }
            case TargetType::Path:
            {
                std::wstring resolved;
                if (!ResolveSystemTarget(c.target, resolved)) { valid = false; break; }
                e.target = resolved;
                e.args = c.args;
                e.iconPath = c.iconPath[0] ? ExpandEnv(c.iconPath) : resolved;
                break;
            }
            default:
                valid = false;
                break;
        }
        if (!valid) continue;

        e.terms.push_back({ e.title, BuildPinyinFields(e.title) });
        for (const auto& alias : SplitAliases(c.aliases))
            e.terms.push_back({ alias, BuildPinyinFields(alias) });
        _entries.push_back(std::move(e));
    }
}

std::vector<std::wstring> SystemIndex::Categories() const
{
    std::vector<std::wstring> out;
    for (const auto& e : _entries)
    {
        if (std::find(out.begin(), out.end(), e.category) == out.end())
            out.push_back(e.category);
    }
    return out;
}

std::vector<ResultItem> SystemIndex::Search(const std::wstring& query, int take) const
{
    struct Scored { const Entry* entry; int score; };
    std::vector<Scored> scored;
    scored.reserve(_entries.size());
    for (const auto& e : _entries)
    {
        int best = 0;
        for (size_t ti = 0; ti < e.terms.size(); ti++)
        {
            const Term& term = e.terms[ti];
            int s = FuzzyScoreApp(term.text, term.py.full, term.py.initials, query);
            if (ti == 0)
            {
                if (EqualsI(term.text, query)) s = std::max(s, 1300);
            }
            else
            {
                s = (int)(s * 0.95);
                if (EqualsI(term.text, query)) s = std::max(s, 1420);
            }
            if (s > best) best = s;
        }
        if (best <= 0) continue;
        int total = best + e.priority + (e.kind == ResultKind::Setting ? 60 : 40);
        scored.push_back({ &e, total });
    }
    std::sort(scored.begin(), scored.end(), [](const Scored& a, const Scored& b)
    {
        if (a.score != b.score) return a.score > b.score;
        int c = _wcsicmp(a.entry->title.c_str(), b.entry->title.c_str());
        if (c != 0) return c < 0;
        return a.entry->id < b.entry->id;
    });

    std::vector<ResultItem> out;
    for (int i = 0; i < (int)scored.size() && i < take; i++)
    {
        const Entry& e = *scored[i].entry;
        ResultItem item;
        item.kind = e.kind;
        item.targetType = e.targetType;
        item.title = e.title;
        item.subtitle = (e.id == L"env") ? L"系统设置" : e.category;
        item.stableId = L"setup:" + e.id;
        item.target = e.target;
        item.args = e.args;
        item.iconPath = e.iconPath;
        item.score = scored[i].score;
        out.push_back(std::move(item));
    }
    return out;
}