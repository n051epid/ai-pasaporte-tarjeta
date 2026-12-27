#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
namespace passport {
enum class App : uint8_t { Home, Chat, Dictation, Codex, Focus, Monitor, Menu=7, RetiredOtp, Radio, Settings, Words, Slides, Alert, Status, Calendar, Countdown, Torch, Qr, News, Sonar, Rate, Stopwatch, History, Daily, Quake, Quiz, Hacker, Wifi, Sound, Motion, Podcast, Forecast, Noise, Alarm, Stock, Typhoon, Hot, Memo, Wheel, Translate, Guard, Todo, Ledger, Calc, Voice, Walkie, Macro, Score, Feishu, Book, Health, Train, BlackDove, FlightRadar, Attractions, Fishing, PassLkr, Count };

// 每个 App 的简短说明：它做什么、能做什么、大概怎么用。放在枚举旁边，改 App 时顺手维护，
// 让读代码的人不必逐个烧录试机就知道每个功能。顺序与 App 枚举严格一致，static_assert 防漏防错位。
//   name  —— 菜单/语音里显示的名字（与 suite.cpp 的 kProfiles、i18n 词条一致）
//   what  —— 一句话说明它是什么、干什么
//   how   —— 关键用法/按键（详细步骤见 .github/README.md 与 docs/ 下对应专题）
//   needs —— 依赖：联网 / 电脑助手 / 手机，空串表示离线可用
struct AppInfo { const char* name; const char* what; const char* how; const char* needs; };
// 依赖标记统一用这几个词，便于检索："" 离线, "联网", "电脑助手", "联网+电脑助手", "WiFi" 局域网。
inline constexpr AppInfo kAppInfo[]{
    {"时钟与天气","主屏幕：时钟、天气、空气质量与日历，底部滚动提示","短按确认进菜单，长按上下翻页，长按确认返回/息屏","联网"},
    {"小智语音","和小智大模型实时语音对话","按确认开始说话、说完再按一次结束；也可开语音唤醒","联网"},
    {"语音输入","把说出口的话转成文字，实时贴到电脑光标处","进页面即听写；上键换行/发送，下键删整行","电脑助手"},
    {"AI 控制器","在设备上查看电脑里 Codex/Claude/Gemini 等 AI 工具的额度与新回复","上下选工具，确认看最近对话、开电脑上的会话；长按下键全部已读","电脑助手"},
    {"番茄钟","25 分钟专注计时，到点提醒","确认开始/暂停/重置，上下调时长",""},
    {"电脑状态","实时查看电脑的 CPU、内存、进程与网速","进入即显示，可切页看详情","电脑助手"},
    {"","协议保留位（编号 6），不可路由","无",""},
    {"功能列表","六页功能的主菜单，可自定义显示与排序","短按确认进菜单，上下选择，长按上下翻页，长按确认返回",""},
    {"","已退役的一次性验证码功能（编号 8）","无",""},
    {"收音机","按所在城市播放的网络电台","确认播放/暂停，上下换台，长按上键选台（含跨省市）","联网"},
    {"系统设置","配网、城市、语言、亮度音量、唤醒对讲、菜单、联系开发者等","上下选择，确认进入/切换，长按确认返回",""},
    {"背单词","按词库背诵英语单词","上下选词，确认看释义/发音","联网"},
    {"PPT 翻页","当蓝牙翻页笔控制电脑幻灯片","确认进入，上下键翻页",""},
    {"警示灯","屏幕频闪警示灯：红蓝爆闪、七彩、红/黄/白频闪","上下选灯效，确认开关",""},
    {"状态牌","把当前状态显示在屏幕上（开会中、勿扰、改 Bug 中等）","上下选状态，确认显示；可设常亮",""},
    {"万年历","查日历、农历、节气与节假日","上下翻日期，确认看当天详情",""},
    {"倒数日","距离某个日子的倒计时天数","确认添加/编辑，上下切换事项",""},
    {"手电筒","屏幕当手电：白光、暖光、保夜视的红光","上下换色/调亮度，确认开关",""},
    {"二维码","把网址或文字显示成二维码供扫码","在电脑助手网页填内容；设备上下切换、确认放大",""},
    {"财经新闻","浏览财经资讯","上下翻条目，确认看正文","联网"},
    {"蓝牙声纳","扫描附近蓝牙设备并显示信号强度","进入即扫描，上下看设备",""},
    {"汇率","人民币与 47 种货币的换算","上下选币种，长按下键语音添加/查询","联网"},
    {"秒表","计时/计圈","确认开始/暂停，上键计圈，长按下键清零",""},
    {"历史今日","今天历史上的事件","上下翻条目，确认看详情","联网"},
    {"每日一句","每天一句英文名言与翻译","确认刷新/朗读","联网"},
    {"地震速报","近期地震的震级、地点与时间","上下翻记录，确认看详情","联网"},
    {"知识问答","答题闯关","上下选答案，确认提交","联网"},
    {"Hacker News","HN 头条列表","上下翻条目，确认看正文/评论","联网"},
    {"WiFi 探测","扫描周边 WiFi 的名称、信道与信号","进入即扫描，上下看结果",""},
    {"声音","测环境分贝并做声音可视化","进入即显示，确认开始/停止测量",""},
    {"移动监控","用摄像头检测画面变化并提醒，画面在电脑助手看","确认开启/停止监控","电脑助手"},
    {"播客","播放网络播客节目","上下选节目，确认播放，长按上键选期","联网"},
    {"天气预报","所在城市的天气、空气质量与预警","上下看逐时/逐日，确认看详情；城市按 IP 自动定位","联网"},
    {"白噪音","雨声、海浪、粉红/棕/白噪音，带睡眠定时","上下选声音，确认播放，长按下键设定时",""},
    {"闹钟","多组闹钟与倒计时","确认添加/编辑，上下选闹钟；到点全屏响铃",""},
    {"自选股","自选股票行情与涨跌","上下选股，确认看分时/详情","联网"},
    {"台风路径","台风实时路径与预报","上下切台风，确认看详情","联网"},
    {"百度热榜","百度热搜榜 20 条","上下翻条目，确认看详情","联网"},
    {"语音笔记","说话录音并转写成文字笔记，连电脑自动同步","确认开始/结束记录，长按下键看历史","联网"},
    {"随机转盘","自定义选项后随机抽取结果","确认转动/停止，长按上键改模式与选项",""},
    {"中英翻译","中英互译，按住说话即译","确认开始/结束说话","联网"},
    {"离座锁屏","人离开时自动锁电脑，回来自动解锁","确认立即锁屏；开关在设置里","电脑助手"},
    {"待办提醒","待办清单与到点提醒","确认添加/完成，上下切换；语音可增删",""},
    {"语音记账","说一句话记一笔账，按日汇总","确认看当天账目；语音报金额即记账",""},
    {"语音计算器","说算式直接算，也支持按键输入","确认输入，上下选运算符",""},
    {"语音指令","双击确认或喊「你好小智」唤起，用一句话操作所有功能","任意页双击确认键或说唤醒词，说出要打开的功能/要做的事","联网"},
    {"对讲机","同一 WiFi 下的多台设备按频道互相对讲","确认说话/结束，上下调音量，长按上下换频道","WiFi"},
    {"宏观雷达","中国/美国/大宗商品三页宏观指标的走势","上下选指标，确认看走势，长按上下翻页","联网"},
    {"记分牌","比赛计分：乒乓/羽毛/排球自动判局，也支持多人","上下给双方加分，确认撤销，长按下键清零",""},
    {"飞书提醒","电脑上飞书来消息时在设备底部弹出提醒","确认看详情，再按确认朗读","电脑助手"},
    {"电子书","从电脑助手上传 txt 后在设备上翻页阅读","上下翻页，长按上下调字号","电脑助手"},
    {"健康记录","记喝水、体重、血糖、体温、血压等，连电脑同步表格","确认录入，长按上键看历史与趋势",""},
    {"高铁查询","查车次的经停站、检票口、候车室与正晚点","确认说车次，上下看经停，选上/下车站存行程","联网"},
    {"黑鸽语音","自建后端的实时语音对话，支持设备审批","确认开始/结束说话；部署见 deploy/xiaozhi/README.md","联网"},
    {"飞行雷达","看附近飞机的实时位置与航班信息","进入即显示，上下切航班","联网"},
    {"景点","搜附近景点、语音找景区、打卡生成全屏纪念卡","长按上键搜附近，确认打卡/开卡，长按下键切「我的卡牌」","联网"},
    {"上班摸鱼","按地理位置钓附近钓友的鱼，探索真实海域鱼类百科","长按上键搜附近鱼塘，确认抛竿，长按下键看海域图鉴","联网"},
    {"一键锁屏","通过蓝牙键盘发送 Ctrl+Cmd+Q / Win+L 锁住电脑屏幕，长按下键入密码解锁","短按上锁屏，长按下解锁，长按确认返回；密码在网页配网设置",""},
};
static_assert(std::size(kAppInfo)==static_cast<unsigned>(App::Count),"kAppInfo 必须与 App 枚举一一对应");
enum class SettingsPage : uint8_t { List, Wifi, Bluetooth, Brightness, Volume, Idle, Wake, City, Language, Contact };
inline constexpr uint8_t kSettingsRows = 9;

// Compile-time app selection. PASSPORT_APP_MASK has one bit per App enum value; a set
// bit installs that app into the menu. coreApp() (Home/Menu/Voice/Settings) is always
// kept because the runtime needs it. The mask comes from CMake -D... and defaults to
// all-ones so host builds/simulators keep the full catalogue.
//   config/apps/*.txt + scripts/passport_app_config.py generate the mask from a simple
//   "<EnumName>=on|off" list; see docs/getting-started.md §3.
// Source-level trims are independent of the mask; all default to 0 (nothing trimmed).
// The custom build can enable any of them via CMake -D...:
//   PASSPORT_LITE_FONT   - GB2312 level-1 UI font (smaller, no IPA for 背单词)
//   PASSPORT_STUB_AUDIO  - no-op AudioPipe (only for an audio-free build)
//   PASSPORT_NO_WALKIE   - drop the walkie-talkie Opus path
//   PASSPORT_SINGLE_PAGE - collapse the menu to one page
#ifndef PASSPORT_APP_MASK
#define PASSPORT_APP_MASK 0xFFFFFFFFFFFFFFFFull
#endif
#ifndef PASSPORT_LITE_FONT
#define PASSPORT_LITE_FONT 0
#endif
#ifndef PASSPORT_STUB_AUDIO
#define PASSPORT_STUB_AUDIO 0
#endif
#ifndef PASSPORT_NO_WALKIE
#define PASSPORT_NO_WALKIE 0
#endif
#ifndef PASSPORT_SINGLE_PAGE
#define PASSPORT_SINGLE_PAGE 0
#endif
constexpr bool coreApp(App app) {
    return app==App::Home||app==App::Menu||app==App::Voice||app==App::Settings;
}
constexpr bool appEnabled(App app) {
    return coreApp(app)||((PASSPORT_APP_MASK>>static_cast<unsigned>(app))&1ull);
}

// Menu order: themed pages of up to eight (< 9, fitting 3 x 3 grid with breathing room);
// kAllFunctions is the canonical order; kFunctions is the installed subset, built at compile time.
inline constexpr std::array<App,53> kAllFunctions{
    App::Chat,App::BlackDove,App::Memo,App::Dictation, App::Translate,App::Ledger,App::Calc, App::Todo,App::Walkie,
    App::Codex,App::Feishu,App::Monitor, App::Guard,App::Slides,App::PassLkr,App::Status, App::Focus,App::Alarm,
    App::Calendar,App::Countdown,App::Stopwatch, App::Forecast,App::Typhoon,App::Quake, App::FlightRadar,App::Train,App::History,
    App::Rate,App::Stock,App::Macro, App::News,App::Hot,App::Hacker, App::Quiz,App::Daily,
    App::Book,App::Words,App::Radio, App::Podcast,App::Noise,App::Sound, App::Sonar,App::Score,
    App::Torch,App::Alert,App::Wheel, App::Motion,App::Wifi,App::Qr, App::Health,App::Attractions,App::Fishing,App::Settings};
struct EnabledApps { std::array<App,64> items{}; uint8_t count{}; };
constexpr EnabledApps collectApps() {
    EnabledApps out{};
    for(App app:kAllFunctions) if(appEnabled(app)) out.items[out.count++]=app;
    return out;
}
inline constexpr EnabledApps kEnabledApps=collectApps();
inline constexpr auto kFunctions=[]{
    std::array<App,kEnabledApps.count> out{};
    for(unsigned i=0;i<kEnabledApps.count;++i) out[i]=kEnabledApps.items[i];
    return out;
}();
inline constexpr const char* kMenuPages[]{"小智 · 语音","电脑 · 办公","时间 · 气象","财经 · 资讯","学习 · 影音","工具 · 设置"};
// The canonical boundaries in kAllFunctions. Page names stay indexed by the canonical group,
// so a standalone build can still leave the other five groups empty.
inline constexpr unsigned kAllMenuStarts[]{0,9,18,27,35,43,53};
constexpr std::array<unsigned,7> collectMenuStarts() {
    std::array<unsigned,7> out{};
    for(unsigned i=0;i<out.size();++i){
        unsigned count=0;
        for(unsigned j=0;j<kAllMenuStarts[i];++j) if(appEnabled(kAllFunctions[j])) ++count;
        out[i]=count;
    }
    return out;
}
inline constexpr auto kMenuStarts=collectMenuStarts();
static_assert(std::size(kMenuStarts)==std::size(kMenuPages)+1);
inline constexpr unsigned menuPageOf(unsigned index){unsigned p=0;while(p+1<kMenuStarts.size()&&index>=kMenuStarts[p+1])++p;return p;}
// The canonical category of an app (independent of which other apps are installed).
constexpr unsigned appCategory(App app) {
    for(unsigned i=0;i+1<std::size(kAllMenuStarts);++i)
        for(unsigned j=kAllMenuStarts[i];j<kAllMenuStarts[i+1];++j)
            if(kAllFunctions[j]==app) return i;
    return 0;
}
// 百度热搜: the items kept, and the tag of the pinned one (Baidu's own tags: 1 新, 3 热).
inline constexpr unsigned kHotRows = 20;
inline constexpr uint8_t kHotPinned = 255;
// Warning light frames: one colour per 125 ms step, 0 = dark. Up/Down picks the pattern.
struct AlertMode { const char* name; uint8_t count; uint32_t colors[14]; };
inline constexpr AlertMode kAlertModes[]{
    {"红蓝爆闪",8,{0xff0000,0,0xff0000,0,0x0030ff,0,0x0030ff,0}},
    {"七彩闪烁",14,{0xff0000,0,0xff8000,0,0xffff00,0,0x00ff00,0,0x00ffff,0,0x0030ff,0,0xff00ff,0}},
    {"红色频闪",2,{0xff0000,0}},
    {"黄色频闪",2,{0xffb000,0}},
    {"白色频闪",2,{0xffffff,0}},
};
// 白噪音 (NoiseGen kinds in order) and the sleep timer's choices in minutes (收音机 and 播客 share them).
struct NoiseSound { const char* name; const char* note; };
inline constexpr NoiseSound kNoiseSounds[]{{"雨声","细雨沙沙，夹着雨滴"},{"海浪","潮起潮落，约 8 秒一浪"},{"粉红噪音","柔和均匀，适合专注"},{"棕噪音","低沉厚重，适合入睡"},{"白噪音","明亮的沙沙声，遮住人声"}};
inline constexpr uint8_t kNoiseTimers[]{0,15,30,60,90};
constexpr uint8_t nextSleepTimer(uint8_t minutes){unsigned at=0;while(at<std::size(kNoiseTimers)&&kNoiseTimers[at]!=minutes)++at;return kNoiseTimers[(at+1)%std::size(kNoiseTimers)];}
static_assert(nextSleepTimer(0)==15&&nextSleepTimer(60)==90&&nextSleepTimer(90)==0&&nextSleepTimer(7)==15);
// Status sign presets: text ('\n' breaks the line), English tag, card colour.
// generate_passport_font.py draws the 48 px status font from the characters between the markers.
struct StatusLabel { const char* text; const char* tag; uint32_t color; };
// status-font-begin
inline constexpr StatusLabel kStatusLabels[]{
    {"开会中","IN A MEETING",0xe5484d},
    {"专注中\n勿扰","DO NOT DISTURB",0xe5484d},
    {"电话中","ON A CALL",0xe5484d},
    {"蹲坑中","BE RIGHT BACK",0xf59e0b},
    {"吃饭中","LUNCH BREAK",0xf59e0b},
    {"马上回来","BE RIGHT BACK",0xf59e0b},
    {"外出中","OUT OF OFFICE",0xf59e0b},
    {"午休中\n勿扰","NAP TIME",0x8b5cf6},
    {"思考人生","THINKING",0x8b5cf6},
    {"欢迎打扰","AVAILABLE",0x22c55e},
    {"摸鱼中","SLACKING",0x22c55e},
    {"改Bug中","DEBUGGING",0x3b82f6},
    {"编译中\n别催","BUILDING",0x3b82f6},
    {"加班中","WORKING LATE",0x3b82f6},
    {"面试中","INTERVIEW",0xe5484d},
    {"已下班","OFF DUTY",0x64748b},
};
// status-font-end
// Local pages where Confirm-to-Confirm speech becomes one line of text (语音笔记's cloud task, one phrase a turn):
// 状态牌's label, 随机转盘's mode or options, a todo, a ledger entry, an alarm, a 倒数日 event, a sum to work out.
constexpr bool speaksOnce(App app){return app==App::Status||app==App::Wheel||app==App::Todo||app==App::Ledger||app==App::Calc||app==App::Alarm||app==App::Countdown||app==App::Health;}
// Pages that also take one spoken phrase ("speak" to the device's task) though they are not local: 汇率 and 自选股
// (a long Up), Settings > 所在城市, and 高铁查询's train (Confirm on its card).
constexpr bool speaksToo(App app){return app==App::Rate||app==App::Stock||app==App::Settings||app==App::Train||app==App::Attractions;}
// Pages whose cloud connection stays open between phrases (Confirm starts and ends each): 语音笔记 and 中英翻译.
constexpr bool keepsListening(App app){return app==App::Memo||app==App::Translate;}
// 语音指令 (App::Voice, not in the menu): 你好小智 opens it; one phrase, heard through 语音笔记's own XiaoZhi identity so
// nothing reaches 小智语音's history or memory, opens a badge page or a Mac program.
constexpr bool needsComputer(App app){return app==App::Dictation||app==App::Codex||app==App::Monitor||app==App::Guard||app==App::Feishu;}
constexpr bool voiceChat(App app){return app==App::Chat||app==App::BlackDove;}
constexpr bool needsInternet(App app){return app==App::Home||voiceChat(app)||app==App::Radio||app==App::Words||app==App::News||app==App::Rate||app==App::History||app==App::Daily||app==App::Quake||app==App::Quiz||app==App::Hacker||app==App::Podcast||app==App::Forecast||app==App::Stock||app==App::Macro||app==App::Typhoon||app==App::Hot||app==App::Memo||app==App::Translate||app==App::Voice||app==App::Train||app==App::FlightRadar||app==App::Attractions||app==App::Fishing;}
// 汇率: currencies offered on the phone setup page and by voice (ISO code, Chinese name).
struct Currency { const char* code; const char* name; };
inline constexpr Currency kCurrencies[]{{"CNY","人民币"},{"USD","美元"},{"EUR","欧元"},{"JPY","日元"},{"HKD","港币"},{"GBP","英镑"},{"KRW","韩元"},
    {"TWD","新台币"},{"MOP","澳门元"},{"SGD","新加坡元"},{"AUD","澳元"},{"CAD","加元"},{"NZD","新西兰元"},{"CHF","瑞士法郎"},{"THB","泰铢"},
    {"MYR","林吉特"},{"VND","越南盾"},{"PHP","菲律宾比索"},{"IDR","印尼盾"},{"INR","印度卢比"},{"RUB","卢布"},{"AED","迪拉姆"},{"SEK","瑞典克朗"},
    {"TRY","土耳其里拉"},{"BRL","巴西雷亚尔"},{"MXN","墨西哥比索"},{"ARS","阿根廷比索"},{"CLP","智利比索"},{"ZAR","南非兰特"},{"EGP","埃及镑"},
    {"SAR","沙特里亚尔"},{"QAR","卡塔尔里亚尔"},{"KWD","科威特第纳尔"},{"ILS","以色列谢克尔"},{"NOK","挪威克朗"},{"DKK","丹麦克朗"},{"PLN","波兰兹罗提"},
    {"CZK","捷克克朗"},{"HUF","匈牙利福林"},{"UAH","乌克兰格里夫纳"},{"KZT","哈萨克坚戈"},{"MNT","蒙古图格里克"},{"LAK","老挝基普"},{"KHR","柬埔寨瑞尔"},
    {"MMK","缅甸元"},{"NPR","尼泊尔卢比"},{"LKR","斯里兰卡卢比"},{"PKR","巴基斯坦卢比"},{"BDT","孟加拉塔卡"}};
constexpr const char* currencyName(const char* code){for(auto& c:kCurrencies){const char *a=c.code,*b=code;while(*a&&*a==*b){++a;++b;}if(!*a&&!*b)return c.name;}return code;}
// Torch colours (白光, 暖光, 红光 keeps night vision); Up/Down steps the brightness by 20%.
inline constexpr uint32_t kTorchColors[]{0xffffff,0xffc070,0xff2000};
inline constexpr const char* kTorchNames[]{"白光","暖光","红光"};
constexpr const char* computerConnectionHint(bool usb,bool bluetooth,bool assistant){
    if(!usb&&!bluetooth)return "请连接电脑蓝牙";
    return assistant?nullptr:"请启动电脑助手";
}
}
