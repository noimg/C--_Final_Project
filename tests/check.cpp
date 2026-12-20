#include "../src/table.h"
#include <cstdio>
#include <iostream>
#include <set>
#include <cstdlib>
using namespace cards;
static void check(bool ok,const char* test) {
    std::cout<<(ok?"PASS  ":"FAIL  ")<<test<<std::endl;
    if(!ok) std::exit(1);
}
static bool unchanged(Session& s,int code) {
    auto before=s.encode();
    auto log=s.game().log();
    auto v=s.game().view();
    auto result=s.game().result();
    return !s.act(code) && s.encode()==before && log==s.game().log() &&
        result==s.game().result() && v.bottom==s.game().view().bottom &&
        v.top==s.game().view().top && v.stock==s.game().view().stock;
}
static bool playRound(Session& s,bool& tested) {
    auto v=s.game().view();
    if(v.canPlay.empty()) return false;
    int pick=-1;
    for(size_t i=0;i<v.canPlay.size();++i) {
        if(v.canPlay[i]) pick=v.bottom[i];
        else {
            if(!unchanged(s,v.bottom[i])) return false;
            tested=true;
        }
    }
    return pick>=0 && s.act(pick) && unchanged(s,pick);
}
int main(int argc,char** argv) {
    const Text path=L"workshop-test.save";
    Workshop work(42);
    if(argc==2 && std::string(argv[1])=="reload") {
        Workshop expected(42);
        expected.active().act(Stand);
        expected.select(1);
        bool tested=false;
        playRound(expected.active(),tested);
        Workshop restarted(999);
        check(restarted.load(path) && restarted.snapshot()==expected.snapshot() &&
            restarted.active().game().log()==expected.active().game().log() &&
            restarted.active().act(Next),"10 Restart in new process, restore both games and continue");
        _wremove(path.c_str());
        return 0;
    }
    Deck<PokerCard> d(PokerCard::standardPack(),42);
    std::set<int> ids;
    for(int i=0;i<52;i++) ids.insert(d.draw().id());
    bool empty=false;
    try { d.draw(); } catch(const std::out_of_range&) { empty=true; }
    check(ids.size()==52 && empty && d.size()==0,"01 Unique deck, 53rd draw rejected");
    Session& bj=work.active();
    View v=bj.game().view();
    check(v.top.size()==2 && v.top[1]==-1 && v.bottom.size()==2 && v.stock==L"余牌  48",
          "02 Initial two hands and hidden card");
    std::unique_ptr<Card> face(new PokerCard(0));
    check(face->typeKey()=="poker" && face->name()==L"♠A" &&
          points({PokerCard(0),PokerCard(13),PokerCard(8)})==21 && points({PokerCard(0),PokerCard(12),PokerCard(9)})==21 &&
          points({PokerCard(0),PokerCard(13),PokerCard(12)})==12,"03 Soft and hard ace boundaries");
    check(!work.select(99) && unchanged(bj,-1) && unchanged(bj,999),"04 Invalid index and commands unchanged");
    check(bj.act(Stand) && bj.stats().total()==1 && bj.game().view().top[1]>=0 &&
        unchanged(bj,Hit) && unchanged(bj,Stand),"05 Stand, reveal, count once and reject after end");
    check(beats(PokerCard(1),PokerCard(13),0) && !beats(PokerCard(13),PokerCard(1),2) && beats(PokerCard(0),PokerCard(12),2),
          "06 Trump, off-suit, ace high");
    bool tested=false,ok=true;
    for(int seed=0;seed<300 && ok;seed++) {
        Session s(1,seed);
        for(int i=0;i<8 && ok;i++) {
            ok=unchanged(s,Next) && playRound(s,tested);
            Session t(1,0);
            ok=ok && t.restore(s.encode()) && t.game().log()==s.game().log();
            if(i!=7) ok=ok && s.act(Next);
        }
        auto end=s.game().view();
        ok=ok && end.bottom.empty() && end.top.empty() &&
            std::stoi(end.bottomScore)+std::stoi(end.topScore)==9 &&
            s.stats().win+s.stats().loss==1 && unchanged(s,Next);
    }
    check(ok && tested,"07 300 complete trick games, illegal follow rejected, replay and nine points");
    std::string before=work.snapshot();
    std::string corrupt=before;
    corrupt[0]='X';
    check(!work.restore(corrupt) && !work.restore(before.substr(0,before.size()-3)) &&
        !bj.restore(bj.encode()+" 52") && work.snapshot()==before,"08 Corrupt, truncated or illegal replay leaves tables intact");
    work.select(1);
    check(playRound(work.active(),tested) && work.save(path),"09 Save both games with trick in progress");
    int naturals=0,busts=0,ties=0;
    for(int seed=0;seed<1000;seed++) {
        Session s(0,seed);
        if(s.game().result()!=Playing) ++naturals;
        while(s.game().result()==Playing) {
            if(!s.act(std::stoi(s.game().view().bottomScore)<17?Hit:Stand)) return 1;
        }
        auto end=s.game().view();
        int p=std::stoi(end.bottomScore),c=std::stoi(end.topScore);
        if(p>21) ++busts;
        if(p==c) ++ties;
        Outcome expected=p>21?Lost:c>21 || p>c?Won:p==c?Draw:Lost;
        if(s.game().result()!=expected || end.top[1]<0) return 1;
        s.deal(42);
        if(s.stats().total()!=1) return 1;
    }
    check(naturals && busts && ties,"11 1000 blackjack deals with naturals, busts, ties and persistent scores");

    Session tarot(2,42);
    bool tok=!tarot.game().view().tarot.empty() && tarot.game().view().tarot[0].card<0 &&
             !tarot.game().view().tarot[0].faceUp;
    tok=tok && unchanged(tarot,TarotReveal) && unchanged(tarot,Stand);
    tok=tok && tarot.act(TarotDraw);
    View drawn=tarot.game().view();
    tok=tok && drawn.tarot.size()==1 && drawn.tarot[0].card>=0 && !drawn.tarot[0].faceUp &&
             !drawn.tarot[0].reversed && drawn.buttons.size()==1 && drawn.buttons[0].code==TarotReveal;
    tok=tok && unchanged(tarot,TarotDraw) && unchanged(tarot,Stand);
    tok=tok && tarot.act(TarotReveal) && tarot.game().result()==Completed;
    tok=tok && tarot.game().view().tarot[0].faceUp && tarot.game().view().tarot[0].card==drawn.tarot[0].card;
    bool shownReversed=tarot.game().view().tarot[0].reversed;
    tok=tok && unchanged(tarot,TarotReveal) && unchanged(tarot,TarotDraw) && unchanged(tarot,Next) &&
             tarot.stats().total()==0;
    std::string encoded=tarot.encode();
    Session saved(2,999);
    tok=tok && saved.restore(encoded) && saved.encode()==encoded && saved.game().result()==Completed &&
             saved.stats().total()==0 && saved.game().view().tarot[0].reversed==shownReversed;
    int upright=0,reversed=0;
    for(int seed=0;seed<64;++seed) {
        Session g(2,seed);
        if(!g.act(TarotDraw) || !g.act(TarotReveal)) return 1;
        bool rev=g.game().view().tarot[0].reversed;
        (rev?reversed:upright)++;
        Session h(2,999);
        if(!h.restore(g.encode()) || h.game().view().tarot[0].reversed!=rev) return 1;
    }
    tok=tok && upright>0 && reversed>0;
    check(tok,"13 Single-card guidance: draw, reveal, reject and restore");

    const std::string legacy=
        "WORKSHOP-1 0\n"
        "blackjack 42 0 0 0\n"
        "trump 43 0 0 0\n"
        "993338725\n";
    Workshop migrated(7);
    bool mok=migrated.restore(legacy) && migrated.snapshot().find("WORKSHOP-2 0\n")==0 &&
             migrated.at(2).rules().key=="tarot" && migrated.at(2).game().view().tarot[0].card==-1 &&
             migrated.at(0).encode()=="blackjack 42 0 0 0" && migrated.at(1).encode()=="trump 43 0 0 0";
    std::string v2=migrated.snapshot();
    Workshop reopen(9);
    mok=mok && reopen.restore(v2) && reopen.snapshot()==v2;
    check(mok,"14 WORKSHOP-1 save migrates to v2 with an empty tarot table");
}
