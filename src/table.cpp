#include "table.h"
#include <algorithm>
#include <random>
#include <sstream>
#include <cstdio>
#include <windows.h>

namespace cards {
Text Card::name() const {
    static const wchar_t* ranks[] = {L"",L"A",L"2",L"3",L"4",L"5",L"6",L"7",
                                    L"8",L"9",L"10",L"J",L"Q",L"K"};
    return Text(1,L"♠♥♦♣"[suit()]) + ranks[rank()];
}
Deck::Deck(uint32_t seed) {
    for(int i=0;i<52;++i) pack_.push_back(Card(i));
    // Explicit Fisher-Yates and rejection sampling keep replays portable.
    std::mt19937 rng(seed);
    for(uint32_t n=52;n>1;--n) {
        uint32_t x;
        do { x=rng(); } while(x < uint32_t(-n)%n);
        std::swap(pack_[n-1],pack_[x%n]);
    }
}
Card Deck::draw() {
    if(pack_.empty()) throw std::out_of_range("empty deck");
    Card c=pack_.back();
    pack_.pop_back();
    return c;
}
void Game::compare(int mine, int theirs) {
    outcome = mine==theirs ? Draw : mine>theirs ? Won : Lost;
    events.push_back(outcome==Won ? L"你赢得了本局" : outcome==Draw ? L"本局平手" : L"对手赢得了本局");
}
View Game::hands(bool conceal, bool showFirst) const {
    View v;
    for(size_t i=0;i<cpu.size();++i)
        v.top.push_back(!conceal || (i==0 && showFirst) ? cpu[i].id() : -1);
    for(Card c:player) v.bottom.push_back(c.id());
    return v;
}
Session::Session(size_t i,uint32_t seed)
    : index_(i),seed_(seed),current(rules().create(seed)) {}
Stats Session::stats() const {
    Stats s=previous;
    switch(game().result()) {
        case Won: ++s.win; break;
        case Lost: ++s.loss; break;
        case Draw: ++s.draw; break;
        default: break;
    }
    return s;
}
bool Session::act(int code) {
    if(game().result()!=Playing || !current->act(code)) return false;
    moves.push_back(code);
    return true;
}
void Session::deal(uint32_t seed) {
    previous=stats();
    seed_=seed;
    moves.clear();
    current=rules().create(seed);
}
std::string Session::encode() const {
    std::ostringstream out;
    out<<rules().key<<' '<<seed_<<' '<<previous.win<<' '<<previous.draw<<' '<<previous.loss;
    for(int move:moves) out<<' '<<move;
    return out.str();
}
bool Session::restore(const std::string& line) {
    std::istringstream in(line);
    std::string key;
    uint32_t seed;
    Stats s;
    if(!(in>>key>>seed>>s.win>>s.draw>>s.loss) || key!=rules().key) return false;
    for(int n:{s.win,s.draw,s.loss}) if(n<0 || n>100000000) return false;
    Session temp(index_,seed);
    temp.previous=s;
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
    std::string body="WORKSHOP-1 "+std::to_string(selected)+"\n";
    for(const auto& session:tables) body+=session.encode()+"\n";
    return body+std::to_string(checksum(body))+"\n";
}
bool Workshop::restore(const std::string& data) {
    if(data.size()>16384) return false;
    std::istringstream in(data);
    Workshop draft(0);
    std::string line;
    if(!(in>>line>>draft.selected) || draft.selected>=tables.size()) return false;
    std::getline(in,line);
    for(auto& session:draft.tables)
        if(!std::getline(in,line) || !session.restore(line)) return false;
    // Require canonical encoding, complete legal replay and matching checksum.
    if(draft.snapshot()!=data) return false;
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
