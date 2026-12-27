#pragma once
// 赛博钓鱼 · 固件客户端逻辑（自包含、可主机编译验证）。
// 职责：① 构造后端请求；② 解析响应填入 fishing::View；③ 按键状态机。
// HTTP 传输由宿主注入（固件里即 NativeServices::fetch）。
#include "fishing.hpp"
#include "mini_json.hpp"
#include <cstdio>
#include <cmath>

namespace passport {
namespace fishing_client {
using namespace mjson;

static constexpr char kBase[] = "https://aipassport.soloworks.online/api/fishing";

enum class Op : uint8_t { Me, Nearby, Cast, Pond, SeaNearest, Encyclopedia, FishDetail };

struct Request {
    Op op{Op::Me};
    char path[168]{};
    bool post{false};
    char body[160]{};
};

// —— ① 构造请求 ——------------------------------------------------
inline Request reqMe() { Request r; r.op = Op::Me; snprintf(r.path, sizeof(r.path), "%s/me", kBase); return r; }
inline Request reqPond() { Request r; r.op = Op::Pond; snprintf(r.path, sizeof(r.path), "%s/pond", kBase); return r; }
inline Request reqNearby(float lat, float lon) {
    Request r; r.op = Op::Nearby;
    snprintf(r.path, sizeof(r.path), "%s/nearby?lat=%.4f&lng=%.4f&radius=10000", kBase, lat, lon);
    return r;
}
inline Request reqSeaNearest(float lat, float lon) {
    Request r; r.op = Op::SeaNearest;
    snprintf(r.path, sizeof(r.path), "%s/sea/nearest?lat=%.4f&lng=%.4f", kBase, lat, lon);
    return r;
}
inline Request reqEncyclopedia(const char* key) {
    Request r; r.op = Op::Encyclopedia;
    snprintf(r.path, sizeof(r.path), "%s/encyclopedia/%.40s", kBase, key ? key : "");
    return r;
}
inline Request reqCast(const char* client_cast_id, bool use_ticket, float aim_bonus) {
    Request r; r.op = Op::Cast; r.post = true;
    snprintf(r.path, sizeof(r.path), "%s/cast", kBase);
    // 与后端 CastIn 对齐：client_cast_id / use_ticket / aim_bonus
    snprintf(r.body, sizeof(r.body), "{\"client_cast_id\":\"%.48s\",\"use_ticket\":%s,\"aim_bonus\":%.2f}",
             client_cast_id ? client_cast_id : "", use_ticket ? "true" : "false",
             aim_bonus > 0.10f ? 0.10f : (aim_bonus < -0.10f ? -0.10f : aim_bonus));
    return r;
}

// —— ② 解析响应填入 View ——---------------------------------------
// 所有解析函数返回是否成功；字段缺失一律跳过，绝不破坏已有数据。

inline bool parseScience(const JVal* s, fishing::ScienceCard& card);  // 前向声明（fillCast 复用）

// client_cast_id 的 32 位 FNV-1a 摘要：只用来判断"是不是同一竿"，不用于鉴权。
// 存 4 字节而不是 56 字节字符串，是为了不把 Model 顶破 10KiB 预算。
inline uint32_t castIdHash(const char* s) {
    if (!s || !*s) return 0;
    uint32_t h = 2166136261u;
    for (const unsigned char* p = (const unsigned char*)s; *p; ++p) {
        h ^= *p; h *= 16777619u;
    }
    return h ? h : 1;
}

// 把一次 cast 快照（/cast 响应 或 /me 的 pending_cast）填入 last_cast。
// 返回 wait_ms（>0 表示该竿带等待）；place 兼容 fish.origin_place 与顶层 place。
inline uint32_t fillCast(const JVal* root, fishing::View& v) {
    v.has_cast = true;
    auto& c = v.last_cast;
    const JVal* res = root->get("result");       if (res) fishing::setField(c.result, res->asStr());
    const JVal* tier = root->get("radius_tier"); if (tier) fishing::setField(c.radius_tier, tier->asStr());
    const JVal* el = root->get("energy_left");   if (el) c.energy_left = (uint8_t)el->asInt();
    const JVal* lucky = root->get("was_lucky");  if (lucky) c.was_lucky = lucky->asBool();
    const JVal* wm = root->get("wait_ms");       if (wm) c.wait_ms = (uint32_t)wm->asInt();
    const JVal* cid = root->get("client_cast_id"); if (cid) c.cast_id_hash = castIdHash(cid->asStr());
    const JVal* fish = root->get("fish");
    if (fish && fish->type == Type::Obj) {
        const JVal* sp = fish->get("species"); if (sp) fishing::setField(c.species, sp->asStr());
        const JVal* rar = fish->get("rarity"); if (rar) fishing::setField(c.rarity, rar->asStr());
        const JVal* place = fish->get("origin_place"); if (place) fishing::setField(c.place, place->asStr());
    }
    // 来源标注：顶层 place（公共鱼塘/海域捞鱼）优先，覆盖 fish 内字段。
    const JVal* place = root->get("place"); if (place && place->type == Type::Str) fishing::setField(c.place, place->asStr());
    const JVal* sci = root->get("science"); if (sci) parseScience(sci, c.science);
    return c.wait_ms;
}

// 是否用本次响应的等待字段启动/恢复倒计时。
// newCast: 响应里 wait_ms>0（本次就是抛竿）；resume: rw 带回的剩余毫秒；
// alreadyWaiting: suite 侧当前是否已在倒计时。
// 关键：切 tab 的 /nearby、/sea 响应也带 c 快照与 rw（native 未递减的残留值），
// 若此时已在倒计时，绝不能用 rw 重设 deadline，否则计时错乱（静待咬钩 00:00 卡住）。
inline bool shouldStartWait(bool newCast, uint32_t resume, bool alreadyWaiting) {
    return newCast || (resume > 0 && !alreadyWaiting);
}

// native 侧：本次 operation 是否允许把服务端等待恢复信息（rw/wt）下发给 connectivity。
// 进钓鱼页时 live 发的是 "enter"（它在 native 里走默认 reqMe() 分支，确实拉了 /me），
// 显式轮询/到点揭晓发 "me"。两者都必须下发 rw/wt，否则退出重进后服务端有 pending 竿也恢复不了
// ——症状就是"进钓鱼页看不到正在抛的那一杆"。cast 靠 w 走新竿路径，不需要 rw。
inline bool allowsWaitRestore(const char* operation) {
    // 不依赖 strcmp（本头文件未引入 <cstring>）：逐字节比对 "me" / "enter"。
    auto eq = [](const char* s, const char* lit) {
        while (*s && *lit) { if (*s != *lit) return false; ++s; ++lit; }
        return *s == *lit;
    };
    return operation && (eq(operation, "me") || eq(operation, "enter"));
}

// Native→connectivity 的等待同步协议：
//   cast_wait = 本次 /cast 的 wait_ms（只有新抛竿才 >0）；
//   restore_total = /me 的 pending_cast.wait_ms（恢复时的总时长，用于 UI 正计时）；
//   resume = /me 算出的剩余毫秒；alreadyWaiting = suite 侧是否已在倒计时。
// 关键修复：恢复态必须把总时长也带过去，否则 UI 会拿 total=1ms 去除剩余时间，
// 症状就是"静待咬钩 00:00"卡住不动。
struct WaitPlan { bool start; uint32_t total_ms; uint32_t remaining_ms; };
inline WaitPlan planWait(uint32_t cast_wait, uint32_t restore_total, uint32_t resume, bool alreadyWaiting) {
    if (cast_wait > 0) return {true, cast_wait, cast_wait};
    if (resume > 0 && !alreadyWaiting) return {true, restore_total ? restore_total : resume, resume};
    return {false, cast_wait ? cast_wait : restore_total, 0};
}

inline bool parseMe(const char* text, fishing::View& v, char* pool, size_t cap) {
    JsonDoc doc(pool, cap); JVal root;
    if (!doc.parse(text, root)) return false;
    const JVal* e = root.get("energy");        if (e) v.energy = (uint8_t)e->asInt();
    const JVal* em = root.get("energy_max");   if (em) v.energy_max = (uint8_t)em->asInt();
    const JVal* t = root.get("tickets");       if (t) v.tickets = (uint8_t)t->asInt();
    const JVal* luck = root.get("casts_to_lucky"); if (luck) v.casts_to_lucky = (uint8_t)luck->asInt();
    const JVal* alerts = root.get("alerts_unread"); if (alerts) v.alerts_unread = (uint8_t)alerts->asInt();
    // 等待可恢复：pending_cast 带回未揭晓那竿的完整结果 + 服务端已过毫秒，算出剩余等待。
    // 剩余值直接写 wait_left_ms 作中转（native 据此发 rw），不单列 resume_wait_ms。
    v.wait_left_ms = 0;
    const JVal* pc = root.get("pending_cast");
    if (pc && pc->type == Type::Obj) {
        // 只恢复"本地这竿 == 服务端那竿"：本地没有记录（hash=0，重启后）或服务端老快照没带 id 时放行。
        const JVal* remote_cid = pc->get("client_cast_id");
        const uint32_t remote_hash = castIdHash(remote_cid ? remote_cid->asStr() : "");
        const uint32_t local_hash = v.last_cast.cast_id_hash;
        if (local_hash && remote_hash && local_hash != remote_hash) {
            // 服务端 pending 是另一竿：绝不把它的等待套到本地残留状态上。
            v.last_cast.cast_id_hash = local_hash;
        } else {
            uint32_t wm = fillCast(pc, v);              // wait_ms，毫秒（uint32）
            const JVal* elapsed = pc->get("elapsed_ms");
            uint32_t el = elapsed ? (uint32_t)elapsed->asInt() : 0;  // 服务端已过毫秒
            if (wm > el) v.wait_left_ms = (uint32_t)(wm - el);       // 剩余毫秒（单位一致）
            else v.wait_left_ms = 0;  // 已过等待窗口：结果直接可见，不再倒计时
        }
    }
    // 上钩逃离: 服务端懒结算后的提醒（收竿成功 / 鱼跑了）。文案由后端生成，固件原样显示。
    v.hook_notice_id = 0; v.hook_notice_kind = 0; v.hook_notice[0] = 0;
    const JVal* hn = root.get("hook_notice");
    if (hn && hn->type == Type::Obj) {
        const JVal* hid = hn->get("id");   if (hid)   v.hook_notice_id = (uint32_t)hid->asInt();
        const JVal* hk = hn->get("kind");  if (hk)    v.hook_notice_kind = (uint8_t)hk->asInt();
        const JVal* ht = hn->get("text");  if (ht)    fishing::setField(v.hook_notice, ht->asStr());
    }
    const JVal* la = root.get("last_alert");
    if (la && la->type == Type::Obj) {
        const JVal* actor = la->get("actor_mac"); if (actor) fishing::setField(v.last_actor, actor->asStr());
        const JVal* blocked = la->get("blocked"); if (blocked) v.last_alert_blocked = blocked->asBool();
        const JVal* created = la->get("created_at");
        if (created) {
            const char* s = created->asStr();
            // "YYYY-MM-DD HH:MM:SS" → 取 "HH:MM"（索引 11..15）
            if (s && strlen(s) >= 16) { char hm[6] = {s[11], s[12], s[13], s[14], s[15], 0}; fishing::setField(v.last_alert_hm, hm); }
        }
    }
    // 鱼塘列表：进钓鱼页只拉 /me（不拉 /pond），后端把最近 6 条已入塘的鱼放在 pond_fish。
    // 不解析这里，鱼塘页 v.fish[] 就是空的，会误显示"鱼塘还空着"（明明钓到了却看不到）。
    // 只在带 pond_fish 时重置列表：切 tab 的 /nearby /pond 复用 parseMe 时不应误清鱼列表。
    const JVal* pf = root.get("pond_fish");
    if (pf && pf->type == Type::Arr) {
        fishing::resetFish(v);
        for (uint16_t i = 0; i < pf->nitems && v.fish_count < fishing::kMaxFish; ++i) {
            const JVal* f = pf->at(i);
            if (!f || f->type != Type::Obj) continue;
            auto& row = v.fish[v.fish_count++];
            const JVal* id  = f->get("id");           if (id)  row.id = (uint32_t)id->asInt();
            const JVal* sp  = f->get("species");      if (sp)  fishing::setField(row.species, sp->asStr());
            const JVal* rar = f->get("rarity");       if (rar) fishing::setField(row.rarity, rar->asStr());
            const JVal* pl  = f->get("origin_place"); if (pl)  fishing::setField(row.place, pl->asStr());
        }
    }
    fishing::setField(v.device_id, root.get("mac") ? root.get("mac")->asStr() : "");
    return true;
}

inline bool parsePond(const char* text, fishing::View& v, char* pool, size_t cap) {
    JsonDoc doc(pool, cap); JVal root;
    if (!doc.parse(text, root)) return false;
    fishing::resetFish(v);
    const JVal* fish = root.get("fish");
    if (!fish) fish = root.get("fishes");
    if (!fish || fish->type != Type::Arr) return true;
    for (uint16_t i = 0; i < fish->nitems && v.fish_count < fishing::kMaxFish; ++i) {
        const JVal* f = fish->at(i);
        if (!f || f->type != Type::Obj) continue;
        auto& row = v.fish[v.fish_count++];
        const JVal* sp = f->get("species");  if (sp) fishing::setField(row.species, sp->asStr());
        const JVal* rar = f->get("rarity");  if (rar) fishing::setField(row.rarity, rar->asStr());
        const JVal* place = f->get("origin_place"); if (place) fishing::setField(row.place, place->asStr());
        const JVal* id = f->get("id"); if (id) row.id = (uint32_t)id->asInt();
    }
    return true;
}

inline bool parseNearby(const char* text, fishing::View& v, char* pool, size_t cap) {
    JsonDoc doc(pool, cap); JVal root;
    if (!doc.parse(text, root)) return false;
    fishing::resetPonds(v);
    const JVal* ponds = root.get("ponds");
    if (!ponds || ponds->type != Type::Arr) return true;
    for (uint16_t i = 0; i < ponds->nitems && v.pond_count < fishing::kMaxPonds; ++i) {
        const JVal* p = ponds->at(i);
        if (!p || p->type != Type::Obj) continue;
        auto& row = v.ponds[v.pond_count++];
        const JVal* nick = p->get("nickname"); if (nick) fishing::setField(row.nickname, nick->asStr());
        const JVal* mac = p->get("mac");       if (mac) fishing::setField(row.mac, mac->asStr());
        const JVal* d = p->get("dist_m");      if (d) row.dist_m = (uint32_t)d->asInt();
        const JVal* fc = p->get("fish_count"); if (fc) row.fish_count = (uint8_t)fc->asInt();
    }
    return true;
}

// 解析 /sea/nearest：海域名 + 各水层鱼种
inline bool parseSeaNearest(const char* text, fishing::View& v, char* pool, size_t cap) {
    JsonDoc doc(pool, cap); JVal root;
    if (!doc.parse(text, root)) return false;
    const JVal* area = root.get("area");
    if (area && area->type == Type::Obj) {
        const JVal* n = area->get("name");   if (n) fishing::setField(v.area_name, n->asStr());
        const JVal* sea = area->get("sea");  if (sea) fishing::setField(v.sea_name, sea->asStr());
        const JVal* d = area->get("distance_km"); if (d) v.area_km = (uint32_t)d->asInt();
    }
    fishing::resetBands(v);
    const JVal* bands = root.get("depth_bands");
    if (!bands || bands->type != Type::Arr) return true;
    for (uint16_t i = 0; i < bands->nitems && v.band_count < fishing::kMaxBands; ++i) {
        const JVal* b = bands->at(i);
        if (!b || b->type != Type::Obj) continue;
        auto& band = v.bands[v.band_count++];
        const JVal* bn = b->get("band_name"); if (bn) fishing::setField(band.name, bn->asStr());
        const JVal* fish = b->get("fish");
        band.fish_count = 0;
        if (fish && fish->type == Type::Arr) {
            for (uint16_t j = 0; j < fish->nitems && band.fish_count < fishing::kMaxBandFish; ++j) {
                const JVal* f = fish->at(j);
                if (!f || f->type != Type::Obj) continue;
                auto& row = band.fish[band.fish_count++];
                const JVal* fn = f->get("name"); if (fn) fishing::setField(row.name, fn->asStr());
                const JVal* rar = f->get("rarity"); if (rar) fishing::setField(row.rarity, rar->asStr());
            }
        }
    }
    return true;
}

// 解析 /encyclopedia/{key} 或 /fish/{id}.science / cast 结果里的科普卡
inline bool parseScience(const JVal* s, fishing::ScienceCard& card) {
    if (!s || s->type != Type::Obj) return false;
    const JVal* cls = s->get("class_name");  if (cls) fishing::setField(card.class_name, cls->asStr());
    const JVal* ord = s->get("order_name");  if (ord) fishing::setField(card.order_name, ord->asStr());
    const JVal* fam = s->get("family_name"); if (fam) fishing::setField(card.family_name, fam->asStr());
    const JVal* sci = s->get("scientific_name"); if (sci) fishing::setField(card.scientific_name, sci->asStr());
    const JVal* dist = s->get("distribution");  if (dist) fishing::setField(card.distribution, dist->asStr());
    const JVal* diet = s->get("diet"); if (diet) fishing::setField(card.diet, diet->asStr());
    const JVal* ident = s->get("identification"); if (ident) fishing::setField(card.identification, ident->asStr());
    const JVal* dmin = s->get("depth_min_m"); if (dmin) card.depth_min = (uint16_t)dmin->asInt();
    const JVal* dmax = s->get("depth_max_m"); if (dmax) card.depth_max = (uint16_t)dmax->asInt();
    const JVal* band = s->get("depth_band"); if (band) fishing::setField(card.depth_band, band->asStr());
    const JVal* thumb = s->get("thumb_path"); if (thumb) fishing::setField(card.thumb_path, thumb->asStr());
    return true;
}

inline bool parseEncyclopedia(const char* text, fishing::View& v, char* pool, size_t cap) {
    JsonDoc doc(pool, cap); JVal root;
    if (!doc.parse(text, root)) return false;
    return parseScience(root.get("card"), v.science);
}

// 解析 /cast 响应：命中鱼 + 来源海域 + 科普卡（与 /me 的 pending_cast 共用 fillCast）
inline bool parseCast(const char* text, fishing::View& v, char* pool, size_t cap) {
    JsonDoc doc(pool, cap); JVal root;
    if (!doc.parse(text, root)) return false;
    // 新抛竿翻篇：清掉上一次"鱼跑了/已收竿"的提醒。
    v.hook_notice_id = 0; v.hook_notice_kind = 0; v.hook_notice[0] = 0;
    fillCast(&root, v);
    // 兼容嵌在 fish 里的旧科普卡格式（fillCast 已读顶层 science）。
    const JVal* fish = root.get("fish");
    if (fish && fish->type == Type::Obj) {
        const JVal* sci = fish->get("science"); if (sci) parseScience(sci, v.last_cast.science);
    }
    return true;
}

// —— ③ 按键状态机 ——-----------------------------------------------
enum class Key : uint8_t { Up, Down, Confirm, LongUp, LongDown, Back };

// 返回本次按键触发的操作（None 表示纯本地状态变化，无需联网）
struct Action { Op op{Op::Me}; bool need_net{false}; char key[40]{}; };
inline Action onKey(fishing::View& v, Key k) {
    Action a;
    // 有一竿正在等待咬钩时，确认键不再抛新竿：屏幕本来就停在"静待咬钩"页显示这一竿，
    // 重复抛竿会消耗体力/券、冲掉当前等待。这里把确认键消费为本地 no-op（不联网）。
    // 上下键/长按切 tab 仍照常，返回键仍由 suite 层处理退出。
    if (v.cast_waiting && k == Key::Confirm) return a;
    switch (v.tab) {
        case fishing::Tab::Nearby:
            if (v.pond_count && (k == Key::Up || k == Key::Down))
                v.pond_index = (v.pond_index + (k == Key::Up ? v.pond_count - 1 : 1)) % v.pond_count;
            if (k == Key::Confirm) { a.need_net = true; a.op = Op::Cast; }
            if (k == Key::LongUp)  { a.need_net = true; a.op = Op::Nearby; }
            if (k == Key::LongDown){ v.tab = fishing::Tab::Sea; a.need_net = true; a.op = Op::SeaNearest; }
            break;
        case fishing::Tab::Sea:
            if (v.band_count && (k == Key::Up || k == Key::Down))
                v.band_index = (v.band_index + (k == Key::Up ? v.band_count - 1 : 1)) % v.band_count;
            if (k == Key::LongUp)  { v.tab = fishing::Tab::Nearby; a.need_net = true; a.op = Op::Nearby; }
            if (k == Key::Confirm) { a.need_net = true; a.op = Op::Cast; }
            break;
        case fishing::Tab::Pond:
            // 我的鱼塘是展示页（整屏水族箱动画）：上下选鱼、确认看科普。
            // 抛竿只在附近/海域进行——不去自己的塘抛竿，所以这里确认键绝不触发 Cast。
            if (v.fish_count && (k == Key::Up || k == Key::Down))
                v.fish_index = (v.fish_index + (k == Key::Up ? v.fish_count - 1 : 1)) % v.fish_count;
            if (k == Key::Confirm && v.fish_count) {
                v.tab = fishing::Tab::Science;
                a.need_net = true; a.op = Op::Encyclopedia;
                // 后端 /encyclopedia/{key} 按 fg_species.key（如 crucian）查，不是按鱼实例 id。
                // 传数字 id 会 404「鱼种不在资料库」→ 科普页显示"未查到"。
                snprintf(a.key, sizeof(a.key), "%s", v.fish[v.fish_index].species);
            }
            // 空鱼塘按确认：带用户去附近鱼塘抛竿（有网络请求和反馈，不会"按了没反应"）。
            if (k == Key::Confirm && !v.fish_count) { v.tab = fishing::Tab::Nearby; a.need_net = true; a.op = Op::Nearby; }
            // 长按上键 = 去附近鱼塘抛竿，顺带刷新附近数据（去到就能抛）。
            if (k == Key::LongUp)  { v.tab = fishing::Tab::Nearby; a.need_net = true; a.op = Op::Nearby; }
            break;
        case fishing::Tab::Science:
            if (k == Key::Back || k == Key::Confirm) v.tab = fishing::Tab::Pond;
            break;
    }
    return a;
}

}  // namespace fishing_client
}  // namespace passport
