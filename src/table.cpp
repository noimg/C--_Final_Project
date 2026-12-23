#include "table.h"
#include <sstream>
#include <cstdio>
#include <windows.h>

namespace cards {
Text PokerCard::name() const {
    static const wchar_t* ranks[] = {L"",L"A",L"2",L"3",L"4",L"5",L"6",L"7",
                                    L"8",L"9",L"10",L"J",L"Q",L"K"};
    return Text(1,L"♠♥♦♣"[suit()]) + ranks[rank()];
}
std::vector<PokerCard> PokerCard::standardPack() {
    std::vector<PokerCard> pack;
    pack.reserve(52);
    for(int i=0;i<52;++i) pack.emplace_back(i);
    return pack;
}
namespace {
struct MajorInfo {
    const wchar_t* name; const wchar_t* english;
    const wchar_t* motto; const wchar_t* reversedMotto;
};
const MajorInfo majorInfo[] = {
    {L"愚者",L"THE FOOL",L"启程 · 信任 · 自由",L"迟疑 · 鲁莽 · 退缩"},
    {L"魔术师",L"THE MAGICIAN",L"意志 · 创造 · 行动",L"分散 · 空谈 · 操控"},
    {L"女祭司",L"THE HIGH PRIESTESS",L"直觉 · 静默 · 秘密",L"蒙蔽 · 焦躁 · 隐瞒"},
    {L"皇后",L"THE EMPRESS",L"丰饶 · 滋养 · 美",L"枯竭 · 忽视 · 失衡"},
    {L"皇帝",L"THE EMPEROR",L"秩序 · 权威 · 稳固",L"僵化 · 专断 · 失序"},
    {L"教皇",L"THE HIEROPHANT",L"传统 · 指引 · 信念",L"叛逆 · 教条 · 失据"},
    {L"恋人",L"THE LOVERS",L"爱 · 结合 · 选择",L"失和 · 犹豫 · 错位"},
    {L"战车",L"THE CHARIOT",L"前进 · 掌控 · 胜利",L"停滞 · 失控 · 迷途"},
    {L"力量",L"STRENGTH",L"勇气 · 温柔 · 自制",L"怯懦 · 怀疑 · 内耗"},
    {L"隐者",L"THE HERMIT",L"内省 · 独行 · 智慧",L"孤立 · 封闭 · 逃避"},
    {L"命运之轮",L"WHEEL OF FORTUNE",L"流转 · 机缘 · 循环",L"停滞 · 抗拒 · 循环"},
    {L"正义",L"JUSTICE",L"公平 · 因果 · 权衡",L"偏颇 · 失衡 · 推诿"},
    {L"倒吊人",L"THE HANGED MAN",L"悬停 · 换位 · 顿悟",L"拖延 · 逃避 · 执迷"},
    {L"死神",L"DEATH",L"终结 · 蜕变 · 新生",L"抗拒 · 停滞 · 眷恋"},
    {L"节制",L"TEMPERANCE",L"平衡 · 调和 · 耐心",L"过度 · 失衡 · 急躁"},
    {L"恶魔",L"THE DEVIL",L"欲望 · 束缚 · 诱惑",L"松绑 · 沉溺 · 阴影"},
    {L"高塔",L"THE TOWER",L"崩塌 · 突变 · 解放",L"逃避 · 延迟 · 恐惧"},
    {L"星星",L"THE STAR",L"希望 · 灵感 · 指引",L"失望 · 迷茫 · 内耗"},
    {L"月亮",L"THE MOON",L"潜意识 · 迷雾 · 梦境",L"迷雾 · 焦虑 · 幻象"},
    {L"太阳",L"THE SUN",L"喜悦 · 活力 · 真理",L"疲惫 · 骄傲 · 失落"},
    {L"审判",L"JUDGEMENT",L"召唤 · 重生 · 领悟",L"迟疑 · 自责 · 逃避"},
    {L"世界",L"THE WORLD",L"完成 · 圆满 · 融通",L"未竟 · 拖延 · 循环"}
};
}
TarotCard::TarotCard(int number)
    : arcana_(TarotArcana::Major),suit_(TarotSuit::None),number_(number) {
    if(number<0 || number>=22) throw std::out_of_range("TarotCard");
}
Text TarotCard::name() const { return majorInfo[number_].name; }
Text TarotCard::english() const { return majorInfo[number_].english; }
Text TarotCard::motto() const { return majorInfo[number_].motto; }
Text TarotCard::reversedMotto() const { return majorInfo[number_].reversedMotto; }
std::vector<TarotCard> TarotCard::majorPack() {
    std::vector<TarotCard> pack;
    pack.reserve(22);
    for(int i=0;i<22;++i) pack.emplace_back(i);
    return pack;
}
void Game::compare(int mine, int theirs) {
    outcome = mine==theirs ? Draw : mine>theirs ? Won : Lost;
    events.push_back(outcome==Won ? L"你赢得了本局" : outcome==Draw ? L"本局平手" : L"对手赢得了本局");
}
View PokerGame::hands(bool conceal, bool showFirst) const {
    View v;
    for(size_t i=0;i<cpu.size();++i)
        v.top.push_back(!conceal || (i==0 && showFirst) ? cpu[i].id() : -1);
    for(const PokerCard& c:player) v.bottom.push_back(c.id());
    return v;
}
View PokerGame::debugHands(const View& base) const {
    View v=base;
    v.debugTopIds.assign(v.top.size(),-1);
    for(size_t i=0;i<v.top.size() && i<cpu.size();++i)
        if(v.top[i]<0) v.debugTopIds[i]=cpu[i].id();
    return v;
}
Session::Session(size_t i,uint32_t seed)
    : index_(i),seed_(seed),mode_(0),current(rules().create(seed_,mode_)) {}
Stats Session::stats() const {
    Stats s=previous;
    switch(game().result()) {
        case Won: ++s.win; break;
        case Lost: ++s.loss; break;
        case Draw: ++s.draw; break;
        case Completed: break;
        default: break;
    }
    return s;
}
bool Session::act(int code) {
    if(game().result()!=Playing || !current->act(code)) return false;
    moves.push_back(code);
    return true;
}
bool Session::deal(uint32_t seed,int mode) {
    if(mode>=0 && mode>=rules().modes) return false;
    int chosen=mode<0 ? mode_ : mode;
    previous=stats();
    seed_=seed;
    mode_=chosen;
    moves.clear();
    current=rules().create(seed_,mode_);
    return true;
}
std::string Session::encode() const {
    std::ostringstream out;
    out<<rules().key<<' '<<seed_<<' '<<mode_<<' '<<previous.win<<' '<<previous.draw<<' '<<previous.loss;
    for(int move:moves) out<<' '<<move;
    return out.str();
}
bool Session::restore(const std::string& line) {
    std::istringstream in(line);
    std::string key;
    uint32_t seed;
    int mode;
    Stats s;
    if(!(in>>key>>seed>>mode>>s.win>>s.draw>>s.loss) || key!=rules().key) return false;
    if(mode<0 || mode>=rules().modes) return false;
    for(int n:{s.win,s.draw,s.loss}) if(n<0 || n>100000000) return false;
    Session temp(index_,seed);
    temp.previous=s;
    temp.mode_=mode;
    temp.current=rules().create(seed,mode);
    int code;
    while(in>>code) if(!temp.act(code)) return false;
    if(temp.encode()!=line) return false;
    *this=std::move(temp);
    return true;
}
Workshop::Workshop(uint32_t seed) {
    for(size_t i=0;i<catalog().size();++i) tables.emplace_back(i,seed+uint32_t(i));
}
bool Workshop::select(size_t i) {
    if(i>=tables.size()) return false;
    selected=i;
    return true;
}
static uint32_t checksum(const std::string& body) {
    uint32_t hash=2166136261u;
    for(unsigned char c:body) hash=(hash^c)*16777619u;
    return hash;
}
std::string Workshop::snapshot() const {
    std::string body="WORKSHOP-4 "+std::to_string(selected)+"\n";
    for(const auto& session:tables) body+=session.encode()+"\n";
    return body+std::to_string(checksum(body))+"\n";
}
// Upgrade the mode-less v2/v1 line format. When upgrading a poker table, the
// old constructor dealt immediately, so record that implicit deal as the
// explicit StartDeal move at the front of the replay list.
static bool upgradeLegacyLine(const std::string& line,std::string& upgraded,bool dealOnStart) {
    std::istringstream in(line);
    std::string key;
    uint32_t seed;
    Stats s;
    if(!(in>>key>>seed>>s.win>>s.draw>>s.loss)) return false;
    std::ostringstream out;
    std::ostringstream legacy;
    out<<key<<' '<<seed<<" 0 "<<s.win<<' '<<s.draw<<' '<<s.loss;
    legacy<<key<<' '<<seed<<' '<<s.win<<' '<<s.draw<<' '<<s.loss;
    if(dealOnStart) out<<' '<<int(StartDeal);
    int code;
    while(in>>code) {
        out<<' '<<code;
        legacy<<' '<<code;
    }
    if(!in.eof() || legacy.str()!=line) return false;
    upgraded=out.str();
    return true;
}
// v3 already stored a mode, so only the implicit first deal of the two poker
// tables has to be recorded. Require the exact old canonical encoding.
static bool upgradeV3Line(const std::string& line,std::string& upgraded,bool dealOnStart) {
    std::istringstream in(line);
    std::string key;
    uint32_t seed;
    int mode;
    Stats s;
    if(!(in>>key>>seed>>mode>>s.win>>s.draw>>s.loss)) return false;
    std::ostringstream out;
    std::ostringstream legacy;
    out<<key<<' '<<seed<<' '<<mode<<' '<<s.win<<' '<<s.draw<<' '<<s.loss;
    legacy<<key<<' '<<seed<<' '<<mode<<' '<<s.win<<' '<<s.draw<<' '<<s.loss;
    if(dealOnStart) out<<' '<<int(StartDeal);
    int code;
    while(in>>code) {
        out<<' '<<code;
        legacy<<' '<<code;
    }
    if(!in.eof() || legacy.str()!=line) return false;
    upgraded=out.str();
    return true;
}
bool Workshop::restore(const std::string& data) {
    if(data.size()>16384) return false;
    std::istringstream in(data);
    Workshop draft(0);
    std::string version;
    size_t chosen=0;
    std::string line;
    if(!(in>>version>>chosen) || chosen>=tables.size()) return false;
    std::getline(in,line);
    if(version=="WORKSHOP-4") {
        for(auto& session:draft.tables)
            if(!std::getline(in,line) || !session.restore(line)) return false;
        draft.selected=chosen;
        // Require canonical encoding, complete legal replay and matching checksum.
        if(draft.snapshot()!=data) return false;
    } else if(version=="WORKSHOP-3") {
        // v3 had no StartDeal: its two poker constructors dealt immediately.
        // Record that deal at the front of their move lists and leave the
        // third (tarot) line untouched. Verify the old checksum and exact old
        // encoding before replacing the current workspace.
        std::string body="WORKSHOP-3 "+std::to_string(chosen)+"\n";
        for(size_t i=0;i<draft.tables.size();++i) {
            std::string oldLine,newLine;
            if(!std::getline(in,oldLine) || !upgradeV3Line(oldLine,newLine,i<2) ||
               !draft.tables[i].restore(newLine)) return false;
            body+=oldLine+"\n";
        }
        if(body+std::to_string(checksum(body))+"\n"!=data) return false;
        draft.selected=chosen;
    } else if(version=="WORKSHOP-2") {
        // v2 had no spread mode. Every old table becomes a single-card (mode 0)
        // table; verify the old checksum and exact legacy encoding before
        // replacing the current workspace.
        std::string body="WORKSHOP-2 "+std::to_string(chosen)+"\n";
        for(size_t i=0;i<draft.tables.size();++i) {
            std::string oldLine,newLine;
            if(!std::getline(in,oldLine) || !upgradeLegacyLine(oldLine,newLine,i<2) ||
               !draft.tables[i].restore(newLine)) return false;
            body+=oldLine+"\n";
        }
        if(body+std::to_string(checksum(body))+"\n"!=data) return false;
        draft.selected=chosen;
    } else if(version=="WORKSHOP-1") {
        // v1 stored the two poker tables without a mode. Upgrade those lines
        // and keep a fresh tarot table in single-card mode.
        if(chosen>=2) return false;
        std::string body="WORKSHOP-1 "+std::to_string(chosen)+"\n";
        for(size_t i=0;i<2;i++) {
            std::string oldLine,newLine;
            if(!std::getline(in,oldLine) || !upgradeLegacyLine(oldLine,newLine,true) ||
               !draft.tables[i].restore(newLine)) return false;
            body+=oldLine+"\n";
        }
        if(body+std::to_string(checksum(body))+"\n"!=data) return false;
        draft.selected=chosen;
    } else return false;
    *this=std::move(draft);
    return true;
}
bool Workshop::save(const Text& path) const {
    Text tmp=path+L".tmp";
    std::string data=snapshot();
    FILE* file=_wfopen(tmp.c_str(),L"wb");
    if(!file) return false;
    bool ok=std::fwrite(data.data(),1,data.size(),file)==data.size();
    ok=std::fclose(file)==0 && ok;
    if(ok && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return true;
    _wremove(tmp.c_str());
    return false;
}
bool Workshop::load(const Text& path) {
    FILE* file=_wfopen(path.c_str(),L"rb");
    if(!file) return false;
    char buf[16385];
    size_t count=std::fread(buf,1,sizeof buf,file);
    bool ok=!std::ferror(file);
    std::fclose(file);
    return ok && restore(std::string(buf,count));
}
}
