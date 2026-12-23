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
static bool sameView(const View& a,const View& b) {
    if(a.tarot.size()!=b.tarot.size() || a.buttons.size()!=b.buttons.size() ||
       a.top!=b.top || a.bottom!=b.bottom || a.canPlay!=b.canPlay ||
       a.debugTopIds!=b.debugTopIds) return false;
    for(size_t i=0;i<a.tarot.size();++i)
        if(a.tarot[i].card!=b.tarot[i].card || a.tarot[i].faceUp!=b.tarot[i].faceUp ||
           a.tarot[i].reversed!=b.tarot[i].reversed) return false;
    for(size_t i=0;i<a.buttons.size();++i)
        if(a.buttons[i].code!=b.buttons[i].code || a.buttons[i].label!=b.buttons[i].label) return false;
    return a.opponent==b.opponent && a.topScore==b.topScore && a.bottomScore==b.bottomScore &&
           a.stock==b.stock && a.banner==b.banner && a.status==b.status && a.hint==b.hint &&
           a.left==b.left && a.right==b.right && a.trump==b.trump &&
           a.awaitingDeal==b.awaitingDeal;
}
static bool unchanged(Session& s,int code) {
    auto before=s.encode();
    auto log=s.game().log();
    auto v=s.game().view();
    auto result=s.game().result();
    return !s.act(code) && s.encode()==before && log==s.game().log() &&
        result==s.game().result() && sameView(v,s.game().view());
}
static uint32_t legacyChecksum(const std::string& body) {
    uint32_t hash=2166136261u;
    for(unsigned char c:body) hash=(hash^c)*16777619u;
    return hash;
}
static std::string legacySave(const std::string& version,size_t chosen,
                              const std::vector<std::string>& lines) {
    std::string body=version+" "+std::to_string(chosen)+"\n";
    for(const std::string& line:lines) body+=line+"\n";
    return body+std::to_string(legacyChecksum(body))+"\n";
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
        bool started=expected.active().act(StartDeal) && expected.active().act(Stand);
        expected.select(1);
        bool tested=false;
        started=started && expected.active().act(StartDeal) && playRound(expected.active(),tested);
        Workshop restarted(999);
        check(started && restarted.load(path) && restarted.snapshot()==expected.snapshot() &&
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
    bool bjStarted=bj.act(StartDeal);
    View v=bj.game().view();
    check(bjStarted && v.top.size()==2 && v.top[1]==-1 && v.bottom.size()==2 && v.stock==L"余牌  48",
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
        ok=s.act(StartDeal) && unchanged(s,StartDeal);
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
    check(work.active().act(StartDeal) && playRound(work.active(),tested) && work.save(path),
          "09 Save both games with trick in progress");
    int naturals=0,busts=0,ties=0;
    for(int seed=0;seed<1000;seed++) {
        Session s(0,seed);
        if(!s.act(StartDeal)) return 1;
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
             drawn.buttons.size()==1 && drawn.buttons[0].code==TarotReveal;
    tok=tok && unchanged(tarot,TarotDraw) && unchanged(tarot,Stand);
    tok=tok && tarot.act(TarotReveal) && tarot.game().result()==Completed;
    tok=tok && tarot.game().view().tarot[0].faceUp && tarot.game().view().tarot[0].card==drawn.tarot[0].card;
    bool shownReversed=tarot.game().view().tarot[0].reversed;
    tok=tok && drawn.tarot[0].reversed==shownReversed;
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
    bool mok=migrated.restore(legacy) && migrated.snapshot().find("WORKSHOP-4 0\n")==0 &&
             migrated.at(2).rules().key=="tarot" && migrated.at(2).mode()==0 &&
             migrated.at(2).game().view().tarot.size()==1 &&
             migrated.at(2).game().view().tarot[0].card==-1 &&
             !migrated.at(2).game().view().awaitingDeal &&
             migrated.at(0).encode()=="blackjack 42 0 0 0 0 57" && migrated.at(1).encode()=="trump 43 0 0 0 0 57" &&
             !migrated.at(0).game().view().awaitingDeal && migrated.at(0).game().view().bottom.size()==2 &&
             !migrated.at(1).game().view().awaitingDeal && migrated.at(1).game().view().bottom.size()==8;
    std::string migratedSnap=migrated.snapshot();
    Workshop reopen(9);
    mok=mok && reopen.restore(migratedSnap) && reopen.snapshot()==migratedSnap;
    check(mok,"14 WORKSHOP-1 save migrates to v4 with an empty single-card tarot table");

    // 15: second tarot mode, ordered reveal, replay and mode persistence.
    bool spreadOk=catalog().size()==3 && catalog()[0].modes==1 && catalog()[1].modes==1 &&
                  catalog()[2].modes==2 && catalog()[2].help.size()>=4;
    Session three(2,42);
    bool dealt3=three.deal(42,1);
    spreadOk=spreadOk && dealt3 && three.mode()==1;
    View empty3=three.game().view();
    spreadOk=spreadOk && empty3.tarot.size()==3 && empty3.banner==L"过去 / 现在 / 未来" &&
             empty3.stock==L"大阿卡纳  ·  22 张" && empty3.status==L"静下心来" &&
             empty3.hint==L"抽三张，依次读一读它们的指引。" &&
             empty3.buttons.size()==1 && empty3.buttons[0].code==TarotDraw &&
             empty3.buttons[0].label==L"抽取三张";
    for(size_t i=0;spreadOk && i<empty3.tarot.size();++i)
        spreadOk=empty3.tarot[i].card==-1 && !empty3.tarot[i].faceUp && !empty3.tarot[i].reversed;
    spreadOk=spreadOk && unchanged(three,TarotReveal) && unchanged(three,Stand) && unchanged(three,Next);

    bool drew3=spreadOk && three.act(TarotDraw);
    spreadOk=spreadOk && drew3;
    View drawn3=three.game().view();
    std::string afterDraw=three.encode();
    spreadOk=spreadOk && drawn3.tarot.size()==3 && drawn3.banner==L"过去 / 现在 / 未来" &&
             drawn3.status==L"牌已抽出" && drawn3.hint==L"按顺序翻开下一张，看看此刻的回应。" &&
             drawn3.buttons.size()==1 && drawn3.buttons[0].code==TarotReveal &&
             drawn3.buttons[0].label==L"翻开下一张";
    std::set<int> seen3;
    for(size_t i=0;spreadOk && i<drawn3.tarot.size();++i) {
        seen3.insert(drawn3.tarot[i].card);
        spreadOk=drawn3.tarot[i].card>=0 && drawn3.tarot[i].card<22 &&
                 !drawn3.tarot[i].faceUp;
    }
    spreadOk=spreadOk && seen3.size()==3 && !three.game().log().empty() &&
             three.game().log().back()==L"抽出三张牌，背面朝上";
    spreadOk=spreadOk && unchanged(three,TarotDraw) && unchanged(three,Stand) &&
             unchanged(three,Next) && three.encode()==afterDraw;

    std::vector<bool> actual3(3,false);
    for(int round=1;round<=3 && spreadOk;++round) {
        spreadOk=three.act(TarotReveal);
        if(!spreadOk) break;
        View cur=three.game().view();
        spreadOk=cur.tarot.size()==3 && cur.banner==L"过去 / 现在 / 未来";
        if(round==1) for(int i=0;i<3;++i) actual3[i]=cur.tarot[i].reversed;
        for(int i=0;spreadOk && i<3;++i) {
            bool open=i<round;
            spreadOk=cur.tarot[i].card==drawn3.tarot[i].card &&
                     cur.tarot[i].faceUp==open &&
                     cur.tarot[i].reversed==actual3[i];
        }
        spreadOk=spreadOk && three.game().result()==(round<3 ? Playing : Completed) &&
                 three.game().log().size()==size_t(2+round);
        if(!spreadOk) break;
        static const wchar_t* position[]={L"过去",L"现在",L"未来"};
        TarotCard card(drawn3.tarot[round-1].card);
        Text expected=L"翻开 "+Text(position[round-1])+L" · "+card.name()+
                      (actual3[round-1]?L"（逆位）":L"（正位）")+L" · "+
                      (actual3[round-1]?card.reversedMotto():card.motto());
        spreadOk=three.game().log().back()==expected;
        if(round<3)
            spreadOk=spreadOk && cur.status==L"牌已抽出" &&
                     cur.hint==L"按顺序翻开下一张，看看此刻的回应。" &&
                     cur.buttons.size()==1 && cur.buttons[0].code==TarotReveal &&
                     cur.buttons[0].label==L"翻开下一张";
    }
    View done3=three.game().view();
    spreadOk=spreadOk && done3.tarot.size()==3 && done3.banner==L"过去 / 现在 / 未来" &&
             done3.status==L"三张牌已翻开" &&
             done3.hint==L"把三张牌连成一段话，留意它们之间的顺序。" &&
             done3.buttons.empty() && three.game().result()==Completed;
    for(size_t i=0;spreadOk && i<done3.tarot.size();++i)
        spreadOk=done3.tarot[i].card==drawn3.tarot[i].card && done3.tarot[i].faceUp &&
                 done3.tarot[i].reversed==actual3[i];
    spreadOk=spreadOk && unchanged(three,TarotReveal) && unchanged(three,TarotDraw) && unchanged(three,Stand);

    std::string encoded3=three.encode();
    Session restored3(2,77);
    bool restoredOk=restored3.restore(encoded3);
    spreadOk=spreadOk && restoredOk && restored3.mode()==1 && restored3.encode()==encoded3 &&
             restored3.game().result()==Completed && restored3.game().log()==three.game().log() &&
             sameView(restored3.game().view(),done3);

    int upright3=0,reversed3=0;
    for(int seed=0;seed<32 && spreadOk;++seed) {
        Session a(2,seed),b(2,0);
        spreadOk=a.deal(seed,1) && b.deal(seed,1);
        std::set<int> unique;
        for(int step=0;step<4 && spreadOk;++step) {
            int code=step==0 ? TarotDraw : TarotReveal;
            spreadOk=a.act(code) && b.act(code) && a.encode()==b.encode() &&
                     a.game().log()==b.game().log() && sameView(a.game().view(),b.game().view());
            if(step==0 && spreadOk) {
                View av=a.game().view();
                spreadOk=av.tarot.size()==3;
                for(size_t i=0;spreadOk && i<av.tarot.size();++i) {
                    unique.insert(av.tarot[i].card);
                    spreadOk=av.tarot[i].card>=0 && av.tarot[i].card<22 && !av.tarot[i].faceUp;
                }
                spreadOk=spreadOk && unique.size()==3;
            }
        }
        spreadOk=spreadOk && a.game().result()==Completed;
        if(spreadOk) {
            View av=a.game().view();
            for(size_t i=0;i<av.tarot.size();++i) (av.tarot[i].reversed?reversed3:upright3)++;
        }
    }
    spreadOk=spreadOk && upright3>0 && reversed3>0;

    bool keptMode=three.deal(100);
    View fresh3=three.game().view();
    spreadOk=spreadOk && keptMode && three.mode()==1 && three.encode()=="tarot 100 1 0 0 0" &&
             fresh3.tarot.size()==3 && fresh3.banner==L"过去 / 现在 / 未来" &&
             fresh3.status==L"静下心来";
    for(size_t i=0;spreadOk && i<fresh3.tarot.size();++i)
        spreadOk=fresh3.tarot[i].card==-1 && !fresh3.tarot[i].faceUp && !fresh3.tarot[i].reversed;

    std::string beforeBad=three.encode();
    View beforeBadView=three.game().view();
    auto beforeBadLog=three.game().log();
    bool badMode1=!three.deal(555,2),badMode2=!three.deal(555,99);
    spreadOk=spreadOk && badMode1 && badMode2 && three.encode()==beforeBad &&
             beforeBadLog==three.game().log() && sameView(beforeBadView,three.game().view());
    Session poker(0,42);
    std::string pokerBefore=poker.encode();
    spreadOk=spreadOk && !poker.deal(42,1) && !poker.deal(42,2) && poker.mode()==0 &&
             poker.encode()==pokerBefore;

    const Text spreadPath=L"spread-mode.save";
    Workshop spreadSaved(5);
    bool ioOk=spreadSaved.select(2) && spreadSaved.active().deal(321,1) &&
              spreadSaved.active().act(TarotDraw) && spreadSaved.active().act(TarotReveal);
    View partial=spreadSaved.active().game().view();
    ioOk=ioOk && spreadSaved.save(spreadPath);
    std::string fullSaved=spreadSaved.snapshot();
    Workshop spreadLoaded(6);
    ioOk=ioOk && spreadLoaded.load(spreadPath) && spreadLoaded.at(2).mode()==1 &&
          spreadLoaded.snapshot()==fullSaved &&
          spreadLoaded.at(2).encode()==spreadSaved.at(2).encode() &&
          spreadLoaded.at(2).game().log()==spreadSaved.at(2).game().log() &&
          sameView(spreadLoaded.at(2).game().view(),partial);
    _wremove(spreadPath.c_str());
    spreadOk=spreadOk && ioOk;
    check(spreadOk,"15 Three-card spread: modes, ordered reveal, replay, restore and rejects");

    // 16: legacy WORKSHOP-3/2/1 checksums, migration and rejection.
    const std::string oldV3=legacySave("WORKSHOP-3",1,{
        "blackjack 42 0 0 0 0 53","trump 43 0 0 0 0 7","tarot 44 0 0 0 0 55 56"});
    Workshop m3(7);
    bool v3ok=m3.restore(oldV3) && m3.snapshot().find("WORKSHOP-4 1\n")==0 &&
        m3.at(0).encode()=="blackjack 42 0 0 0 0 57 53" &&
        m3.at(1).encode()=="trump 43 0 0 0 0 57 7" &&
        m3.at(2).encode()=="tarot 44 0 0 0 0 55 56" &&
        m3.at(0).game().result()!=Playing && m3.at(0).game().view().bottom.size()==2 &&
        !m3.at(1).game().view().awaitingDeal && m3.at(1).game().view().bottom.size()==7 &&
        m3.at(1).game().view().trump>=0 && m3.at(1).game().view().left>=0 &&
        m3.at(1).game().view().buttons.size()==1 && m3.at(1).game().view().buttons[0].code==Next &&
        m3.at(2).game().result()==Completed;
    std::string m3snap=m3.snapshot();
    Workshop m3reopen(8);
    v3ok=v3ok && m3reopen.restore(m3snap) && m3reopen.snapshot()==m3snap &&
           m3reopen.at(0).game().log()==m3.at(0).game().log() &&
           m3reopen.at(1).game().log()==m3.at(1).game().log();

    const std::string oldV2=legacySave("WORKSHOP-2",2,{
        "blackjack 42 0 0 0","trump 43 0 0 0","tarot 44 0 0 0 55 56"});
    Workshop m2(7);
    bool v2ok=m2.restore(oldV2) && m2.snapshot().find("WORKSHOP-4 2\n")==0 &&
        m2.at(0).mode()==0 && m2.at(1).mode()==0 && m2.at(2).mode()==0 &&
        m2.at(0).encode()=="blackjack 42 0 0 0 0 57" &&
        m2.at(1).encode()=="trump 43 0 0 0 0 57" &&
        m2.at(2).encode()=="tarot 44 0 0 0 0 55 56" &&
        !m2.at(0).game().view().awaitingDeal && m2.at(0).game().view().bottom.size()==2 &&
        !m2.at(1).game().view().awaitingDeal && m2.at(1).game().view().bottom.size()==8 &&
        m2.at(2).game().result()==Completed && m2.at(2).game().view().tarot.size()==1 &&
        m2.at(2).game().view().tarot[0].faceUp &&
        m2.at(2).game().view().tarot[0].card>=0 && m2.at(2).game().view().tarot[0].card<22;
    std::string m2snap=m2.snapshot();
    Workshop m2reopen(8);
    v2ok=v2ok && m2reopen.restore(m2snap) && m2reopen.snapshot()==m2snap && m2reopen.at(2).mode()==0;

    const std::string oldV1=legacySave("WORKSHOP-1",0,{"blackjack 42 0 0 0","trump 43 0 0 0"});
    bool v1checksum=oldV1=="WORKSHOP-1 0\nblackjack 42 0 0 0\ntrump 43 0 0 0\n993338725\n";
    Workshop v1(7);
    bool v1ok=v1.restore(oldV1) && v1.snapshot().find("WORKSHOP-4 0\n")==0 &&
        v1.at(0).encode()=="blackjack 42 0 0 0 0 57" && v1.at(1).encode()=="trump 43 0 0 0 0 57" &&
        !v1.at(0).game().view().awaitingDeal && v1.at(0).game().view().bottom.size()==2 &&
        !v1.at(1).game().view().awaitingDeal && v1.at(1).game().view().bottom.size()==8 &&
        v1.at(2).mode()==0 && v1.at(2).game().view().tarot.size()==1 &&
        v1.at(2).game().view().tarot[0].card==-1 && !v1.at(2).game().view().awaitingDeal;

    std::string badSum=oldV2,badV1Sum=oldV1,badV3Sum=oldV3;
    badSum[badSum.size()-2]=(badSum[badSum.size()-2]=='0'?'1':'0');
    badV1Sum[badV1Sum.size()-2]=(badV1Sum[badV1Sum.size()-2]=='0'?'1':'0');
    badV3Sum[badV3Sum.size()-2]=(badV3Sum[badV3Sum.size()-2]=='0'?'1':'0');
    std::string truncatedV2=oldV2.substr(0,oldV2.size()-3);
    std::string truncatedV1=oldV1.substr(0,oldV1.size()-3);
    std::string truncatedV3=oldV3.substr(0,oldV3.size()-3);
    std::string extraV2=oldV2+"extra\n";
    std::string extraV3=oldV3+"extra\n";
    std::string replayBadV2=legacySave("WORKSHOP-2",2,{
        "blackjack 42 0 0 0","trump 43 0 0 0","tarot 44 0 0 0 56"});
    std::string statsBadV2=legacySave("WORKSHOP-2",0,{
        "blackjack 42 100000001 0 0","trump 43 0 0 0","tarot 44 0 0 0"});
    std::string keyBadV2=legacySave("WORKSHOP-2",0,{
        "trump 42 0 0 0","trump 43 0 0 0","tarot 44 0 0 0"});
    std::string chosenBadV2=legacySave("WORKSHOP-2",3,{
        "blackjack 42 0 0 0","trump 43 0 0 0","tarot 44 0 0 0"});
    std::string chosenBadV1=legacySave("WORKSHOP-1",2,{
        "blackjack 42 0 0 0","trump 43 0 0 0"});
    std::string replayBadV1=legacySave("WORKSHOP-1",0,{
        "blackjack 42 0 0 0","trump 43 0 0 0 52 52"});
    std::string nonCanonicalV3=legacySave("WORKSHOP-3",1,{
        "blackjack  42 0 0 0 0 53","trump 43 0 0 0 0 7","tarot 44 0 0 0 0 55 56"});
    std::string prefixedDealV3=legacySave("WORKSHOP-3",1,{
        "blackjack 42 0 0 0 0 57 53","trump 43 0 0 0 0 7","tarot 44 0 0 0 0 55 56"});
    std::string replayBadV3=legacySave("WORKSHOP-3",1,{
        "blackjack 42 0 0 0 0 53 53","trump 43 0 0 0 0 7","tarot 44 0 0 0 0 55 56"});
    std::string replayBadTarotV3=legacySave("WORKSHOP-3",1,{
        "blackjack 42 0 0 0 0 53","trump 43 0 0 0 0 7","tarot 44 0 0 0 0 56"});
    std::string statsBadV3=legacySave("WORKSHOP-3",0,{
        "blackjack 42 0 100000001 0 0","trump 43 0 0 0 0","tarot 44 0 0 0 0"});
    std::string chosenBadV3=legacySave("WORKSHOP-3",3,{
        "blackjack 42 0 0 0 0","trump 43 0 0 0 0","tarot 44 0 0 0 0"});
    Workshop probe(7);
    std::string pristine=probe.snapshot();
    bool rejectOk=!probe.restore(badSum) && !probe.restore(badV1Sum) &&
        !probe.restore(badV3Sum) && !probe.restore(truncatedV2) &&
        !probe.restore(truncatedV1) && !probe.restore(truncatedV3) &&
        !probe.restore(extraV2) && !probe.restore(extraV3) &&
        !probe.restore(replayBadV2) && !probe.restore(replayBadV1) &&
        !probe.restore(replayBadV3) && !probe.restore(replayBadTarotV3) &&
        !probe.restore(statsBadV2) && !probe.restore(statsBadV3) &&
        !probe.restore(keyBadV2) && !probe.restore(chosenBadV2) &&
        !probe.restore(chosenBadV1) && !probe.restore(chosenBadV3) &&
        !probe.restore(nonCanonicalV3) && !probe.restore(prefixedDealV3) &&
        !probe.restore("WORKSHOP-9 0\n");
    rejectOk=rejectOk && probe.snapshot()==pristine;
    check(v3ok && v2ok && v1checksum && v1ok && rejectOk,
          "16 WORKSHOP-3/2/1 legacy checksum, migration and damaged-save rejection");

    // 17: explicit deal stage for the two poker tables, with replay/restore.
    bool dealOk=static_cast<int>(Hit)==52 && static_cast<int>(Stand)==53 &&
                static_cast<int>(Next)==54 && static_cast<int>(TarotDraw)==55 &&
                static_cast<int>(TarotReveal)==56 && static_cast<int>(StartDeal)==57;
    auto waitingView=[](const View& w,int index)->bool {
        if(!w.awaitingDeal || !w.top.empty() || !w.bottom.empty() || !w.canPlay.empty() ||
           !w.tarot.empty() || !w.topScore.empty() || !w.bottomScore.empty() ||
           w.buttons.size()!=1 || w.buttons[0].code!=StartDeal || w.buttons[0].label!=L"开始发牌" ||
           w.status!=L"等待发牌" || w.left!=-1 || w.right!=-1 || w.trump!=-1) return false;
        if(index==0)
            return w.opponent==L"庄家" && w.banner==L"B L A C K J A C K" &&
                   w.hint==L"点击开始发牌，看看这一局的起手牌" && w.stock==L"余牌 52";
        return w.opponent==L"电脑" && w.banner==L"王牌争夺" &&
               w.hint==L"点击开始发牌，翻开指示牌并领取八张手牌" && w.stock==L"指示牌";
    };
    for(int index=0;index<2 && dealOk;++index) {
        for(int seed=0;seed<40 && dealOk;++seed) {
            Session s(index,seed);
            std::string blank=s.encode();
            dealOk=waitingView(s.game().view(),index) && s.game().log().empty() &&
                   s.game().result()==Playing && s.stats().total()==0 &&
                   blank.find(" 57")==std::string::npos;
            for(int code:{int(Hit),int(Stand),int(Next),int(TarotDraw),int(TarotReveal),-1,0,51,58,999})
                dealOk=dealOk && unchanged(s,code);
            dealOk=dealOk && s.encode()==blank && s.act(StartDeal) &&
                   s.encode()==blank+" 57" && !s.game().view().awaitingDeal &&
                   s.game().log().size()>=3 && unchanged(s,StartDeal) && unchanged(s,StartDeal);
            Session copy(index,0);
            dealOk=dealOk && copy.restore(s.encode()) && copy.encode()==s.encode() &&
                   !copy.game().view().awaitingDeal && copy.game().log()==s.game().log() &&
                   sameView(copy.game().view(),s.game().view());
        }
    }

    // Blackjack: the deal produces the same hands and log as the old constructor.
    Deck<PokerCard> refBj(PokerCard::standardPack(),42);
    PokerHand refBjPlayer,refBjCpu;
    for(int i=0;i<2;++i) {
        refBjPlayer.push_back(refBj.draw());
        refBjCpu.push_back(refBj.draw());
    }
    std::vector<Text> bjLog={L"双方各发两张牌",L"庄家明牌 "+refBjCpu[0].name(),
                             L"你的起手牌 "+refBjPlayer[0].name()+L"  "+refBjPlayer[1].name()};
    if(points(refBjPlayer)==21 || points(refBjCpu)==21) {
        bjLog.push_back(L"起手 21 点，直接结算");
        bjLog.push_back(L"庄家亮出 "+refBjCpu[1].name());
    }
    Session bjDeal(0,42);
    dealOk=dealOk && waitingView(bjDeal.game().view(),0) && bjDeal.act(StartDeal) &&
            bjDeal.game().log()==bjLog && bjDeal.game().result()==Playing;
    View bjView=bjDeal.game().view();
    dealOk=dealOk && !bjView.awaitingDeal && bjView.top.size()==2 && bjView.bottom.size()==2 &&
            bjView.top[0]==refBjCpu[0].id() && bjView.top[1]==-1 &&
            bjView.bottom[0]==refBjPlayer[0].id() && bjView.bottom[1]==refBjPlayer[1].id() &&
            bjView.stock==L"余牌  48" && bjView.opponent==L"庄家" &&
            bjView.banner==L"B L A C K J A C K" && bjView.hint==L"庄家在 17 点及以上停牌" &&
            bjView.status==L"轮到你了" && bjView.buttons.size()==2 &&
            bjView.buttons[0].code==Hit && bjView.buttons[0].label==L"要牌" &&
            bjView.buttons[1].code==Stand && bjView.buttons[1].label==L"停牌" &&
            unchanged(bjDeal,StartDeal);

    // Trump: the marker, eight-card hand order and log match the old constructor.
    Deck<PokerCard> refTrump(PokerCard::standardPack(),43);
    int refMarker=refTrump.draw().id();
    PokerHand refTrumpHand,refTrumpCpu;
    for(int i=0;i<8;++i) {
        refTrumpHand.push_back(refTrump.draw());
        refTrumpCpu.push_back(refTrump.draw());
    }
    std::sort(refTrumpHand.begin(),refTrumpHand.end(),[](PokerCard a,PokerCard b) {
        return a.suit()==b.suit() ? a.high()<b.high() : a.suit()<b.suit();
    });
    std::vector<Text> trumpLog={L"翻开 "+PokerCard(refMarker).name()+L"，此花色为王牌",
                                L"双方各发八张牌",L"第一轮由你先出"};
    Session trDeal(1,43);
    dealOk=dealOk && waitingView(trDeal.game().view(),1) && trDeal.act(StartDeal) &&
            trDeal.game().log()==trumpLog && trDeal.game().result()==Playing;
    View trView=trDeal.game().view();
    dealOk=dealOk && !trView.awaitingDeal && trView.bottom.size()==8 && trView.top.size()==8 &&
            trView.trump==refMarker && trView.left==-1 && trView.right==-1 &&
            trView.opponent==L"电脑" && trView.stock==L"指示牌" &&
            trView.banner==L"第 1 / 8 轮" && trView.hint==L"每轮 1 分，末轮 2 分" &&
            trView.status==L"你先出，点击一张手牌" && trView.buttons.empty() &&
            trView.canPlay.size()==8 && unchanged(trDeal,StartDeal);
    for(size_t i=0;dealOk && i<8;++i)
        dealOk=trView.bottom[i]==refTrumpHand[i].id() && trView.top[i]==-1 && trView.canPlay[i];

    // Waiting and started saves both restore faithfully, keeping mode and moves.
    for(int index=0;index<2;++index) {
        Session waiting(index,index==0 ? 42 : 43);
        std::string waitingLine=waiting.encode();
        Session waitingCopy(index,999);
        dealOk=dealOk && waitingLine.find(" 57")==std::string::npos &&
                waitingCopy.restore(waitingLine) && waitingCopy.encode()==waitingLine &&
                waitingCopy.mode()==waiting.mode() && waitingCopy.game().log().empty() &&
                waitingView(waitingCopy.game().view(),index) &&
                sameView(waitingCopy.game().view(),waiting.game().view());
    }
    Session startedBj(0,42);
    dealOk=dealOk && startedBj.act(StartDeal) && startedBj.act(Stand);
    std::string startedBjLine=startedBj.encode();
    Session copyBj(0,7);
    dealOk=dealOk && startedBjLine=="blackjack 42 0 0 0 0 57 53" &&
            startedBj.game().result()!=Playing &&
            copyBj.restore(startedBjLine) && copyBj.encode()==startedBjLine &&
            copyBj.mode()==startedBj.mode() && copyBj.game().result()==startedBj.game().result() &&
            copyBj.game().log()==startedBj.game().log() &&
            sameView(copyBj.game().view(),startedBj.game().view());
    Session startedTr(1,43);
    dealOk=dealOk && startedTr.act(StartDeal);
    View startTrView=startedTr.game().view();
    int trPick=-1;
    for(size_t i=0;i<startTrView.canPlay.size();++i)
        if(startTrView.canPlay[i] && trPick<0) trPick=startTrView.bottom[i];
    dealOk=dealOk && trPick>=0 && startedTr.act(trPick);
    std::string startedTrLine=startedTr.encode();
    Session copyTr(1,7);
    dealOk=dealOk && startedTrLine=="trump 43 0 0 0 0 57 "+std::to_string(trPick) &&
            copyTr.restore(startedTrLine) && copyTr.encode()==startedTrLine &&
            copyTr.mode()==startedTr.mode() && !copyTr.game().view().awaitingDeal &&
            copyTr.game().log()==startedTr.game().log() &&
            sameView(copyTr.game().view(),startedTr.game().view());

    Workshop waitingShop(42);
    std::string waitingSnap=waitingShop.snapshot();
    bool shopWaiting=waitingSnap.find("WORKSHOP-4 0\n")==0 &&
        waitingShop.at(0).encode()=="blackjack 42 0 0 0 0" &&
        waitingShop.at(1).encode()=="trump 43 0 0 0 0" &&
        waitingShop.at(2).encode()=="tarot 44 0 0 0 0" &&
        waitingSnap.find(" 57")==std::string::npos &&
        waitingView(waitingShop.at(0).game().view(),0) &&
        waitingView(waitingShop.at(1).game().view(),1) &&
        !waitingShop.at(2).game().view().awaitingDeal;
    Workshop waitingReload(1);
    shopWaiting=shopWaiting && waitingReload.restore(waitingSnap) &&
        waitingReload.snapshot()==waitingSnap &&
        waitingView(waitingReload.at(0).game().view(),0) &&
        waitingView(waitingReload.at(1).game().view(),1) &&
        waitingReload.at(0).game().log().empty() && waitingReload.at(1).game().log().empty();
    dealOk=dealOk && shopWaiting;
    Workshop startedShop(42);
    bool shopStarted=startedShop.active().act(StartDeal);
    shopStarted=shopStarted && startedShop.select(1) && startedShop.active().act(StartDeal) &&
                startedShop.select(0);
    std::string startedSnap=startedShop.snapshot();
    Workshop startedReload(3);
    shopStarted=shopStarted &&
        startedSnap.find("blackjack 42 0 0 0 0 57\n")!=std::string::npos &&
        startedSnap.find("trump 43 0 0 0 0 57\n")!=std::string::npos &&
        startedSnap.find("tarot 44 0 0 0 0\n")!=std::string::npos &&
        startedReload.restore(startedSnap) && startedReload.snapshot()==startedSnap &&
        !startedReload.at(0).game().view().awaitingDeal &&
        !startedReload.at(1).game().view().awaitingDeal &&
        startedReload.at(0).mode()==startedShop.at(0).mode() &&
        startedReload.at(1).mode()==startedShop.at(1).mode() &&
        startedReload.at(0).game().log()==startedShop.at(0).game().log() &&
        startedReload.at(1).game().log()==startedShop.at(1).game().log() &&
        sameView(startedReload.at(0).game().view(),startedShop.at(0).game().view()) &&
        sameView(startedReload.at(1).game().view(),startedShop.at(1).game().view());
    dealOk=dealOk && shopStarted;

    // Session::deal starts a fresh waiting poker table; tarot keeps its old flow.
    Session rebj(0,42);
    dealOk=dealOk && rebj.act(StartDeal) && rebj.act(Stand) &&
            rebj.game().result()!=Playing && rebj.deal(123) &&
            rebj.mode()==0 && rebj.game().result()==Playing && rebj.game().log().empty() &&
            rebj.stats().total()==1 && waitingView(rebj.game().view(),0) &&
            unchanged(rebj,Stand);
    std::string rebjBlank=rebj.encode();
    dealOk=dealOk && rebjBlank.find("blackjack 123 0 ")==0 &&
            rebjBlank.find(" 57")==std::string::npos && rebj.act(StartDeal) &&
            rebj.encode()==rebjBlank+" 57";
    Session retr(1,43);
    dealOk=dealOk && retr.act(StartDeal);
    View retrView=retr.game().view();
    int retrPick=-1;
    for(size_t i=0;i<retrView.canPlay.size();++i)
        if(retrView.canPlay[i] && retrPick<0) retrPick=retrView.bottom[i];
    dealOk=dealOk && retrPick>=0 && retr.act(retrPick) && retr.act(Next) &&
            retr.deal(456) && retr.encode()=="trump 456 0 0 0 0" && retr.mode()==0 &&
            retr.game().result()==Playing && retr.game().log().empty() &&
            retr.stats().total()==0 && waitingView(retr.game().view(),1) &&
            unchanged(retr,Next) &&
            retr.act(StartDeal) && retr.encode()=="trump 456 0 0 0 0 57";
    Session tarotStage(2,42);
    dealOk=dealOk && !tarotStage.game().view().awaitingDeal &&
            tarotStage.encode()=="tarot 42 0 0 0 0" &&
            unchanged(tarotStage,StartDeal) &&
            tarotStage.act(TarotDraw) && tarotStage.act(TarotReveal) &&
            tarotStage.game().result()==Completed &&
            tarotStage.deal(100) && !tarotStage.game().view().awaitingDeal &&
            tarotStage.encode()=="tarot 100 0 0 0 0" && tarotStage.mode()==0 &&
            tarotStage.game().view().tarot.size()==1 &&
            tarotStage.game().view().tarot[0].card==-1 &&
            tarotStage.game().log().size()==1 && tarotStage.game().result()==Playing &&
            tarotStage.game().view().buttons.size()==1 &&
            tarotStage.game().view().buttons[0].code==TarotDraw &&
            unchanged(tarotStage,StartDeal);
    check(dealOk,"17 Deal stage: waiting, StartDeal, replay and restore");

    // 18: Deck<CardT> primitives and optional unordered-view/search rules.
    {
        bool ok=true;
        Deck<PokerCard> d(PokerCard::standardPack(),1234);
        ok=ok && d.size()==52 && !d.empty();
        ok=ok && d.peek(0).id()==d.top(1)[0].id() && d.top(3)[2].id()==d.peek(2).id();
        auto before=d.orderedSnapshot();
        int pos=d.find([](const PokerCard& c){ return c.id()==7; });
        ok=ok && pos>=0 && pos<52 && d.peek(pos).id()==7;
        bool same=true;
        auto after=d.orderedSnapshot();
        for(size_t i=0;i<before.size();++i) same=same && before[i].id()==after[i].id();
        ok=ok && same && d.size()==52;
        int sp=d.find([](const PokerCard& c){ return c.suit()==0; });
        ok=ok && sp>=0 && d.peek(sp).suit()==0;
        for(int p=0;p<sp;p++) ok=ok && d.peek(p).suit()!=0;
        auto u=d.unorderedSnapshot();
        auto sorted=PokerCard::standardPack();
        std::sort(sorted.begin(),sorted.end(),[](const PokerCard& a,const PokerCard& b){ return a.name()<b.name(); });
        ok=ok && u.size()==52;
        for(size_t i=0;i<u.size() && i<sorted.size();++i) ok=ok && u[i].id()==sorted[i].id();
        ok=ok && !d.faceUp();
        d.flip();
        ok=ok && d.faceUp() && d.peek(0).id()==after[0].id();
        d.flip();
        ok=ok && !d.faceUp();
        PokerCard taken=d.takeAt(pos);
        ok=ok && taken.id()==7 && d.size()==51;
        ok=ok && d.find([](const PokerCard& c){ return c.id()==7; })<0;
        PokerCard first=PokerCard(0);
        ok=ok && d.takeFirst([](const PokerCard& c){ return c.suit()==1; },first) && first.suit()==1;
        d.putOnTop(taken);
        ok=ok && d.peek(0).id()==7;
        d.putOnBottom(taken);
        ok=ok && d.peek(d.size()-1).id()==7;
        bool threw=false;
        try { d.peek(d.size()); } catch(const std::out_of_range&) { threw=true; }
        ok=ok && threw;
        threw=false;
        try { d.takeAt(-1); } catch(const std::out_of_range&) { threw=true; }
        ok=ok && threw;
        Deck<PokerCard> s1(PokerCard::standardPack(),77),s2(PokerCard::standardPack(),77);
        s1.shuffle(); s2.shuffle();
        auto s1o=s1.orderedSnapshot(),s2o=s2.orderedSnapshot();
        same=true;
        for(size_t i=0;i<s1o.size();++i) same=same && s1o[i].id()==s2o[i].id();
        ok=ok && same;
        auto pre=s1.orderedSnapshot();
        s1.shuffle();
        auto post=s1.orderedSnapshot();
        bool changed=false;
        for(size_t i=0;i<pre.size();++i) changed=changed || pre[i].id()!=post[i].id();
        ok=ok && changed;
        Deck<PokerCard> empty;
        ok=ok && empty.empty() && empty.size()==0;
        threw=false;
        try { empty.draw(); } catch(const std::out_of_range&) { threw=true; }
        ok=ok && threw;

        Deck<PokerCard> rule(PokerCard::standardPack(),555);
        DeckRuleOptions off;
        ok=ok && visibleDeckCards(rule,off).empty();
        PokerCard found(0);
        std::vector<Text> log;
        auto denied=searchDeck(rule,off,[](const PokerCard& c){ return c.id()==10; },&found,&log);
        ok=ok && denied.outcome==DeckSearchOutcome::NotAllowed &&
                rule.size()==52 && log.empty() && found.id()!=10;
        DeckRuleOptions viewOnly;
        viewOnly.allowUnorderedView=true;
        auto viewCards=visibleDeckCards(rule,viewOnly);
        ok=ok && viewCards.size()==52 && viewCards[0].id()==rule.unorderedSnapshot()[0].id();
        denied=searchDeck(rule,viewOnly,[](const PokerCard& c){ return c.id()==10; },&found,&log);
        ok=ok && denied.outcome==DeckSearchOutcome::NotAllowed && rule.size()==52 && log.empty();
        DeckRuleOptions searchOnly;
        searchOnly.allowSearch=true;
        denied=searchDeck(rule,searchOnly,[](const PokerCard& c){ return c.id()==10; },&found,&log);
        ok=ok && denied.outcome==DeckSearchOutcome::NotAllowed && rule.size()==52 && log.empty();
        DeckRuleOptions ordered=off;
        ordered.allowOrderedView=true;
        auto ordCards=visibleDeckCards(rule,ordered);
        ok=ok && ordCards.size()==52 && ordCards[0].id()==rule.peek(0).id() &&
                ordCards[51].id()==rule.peek(51).id();

        DeckRuleOptions searchOn;
        searchOn.allowUnorderedView=true;
        searchOn.allowSearch=true;
        Deck<PokerCard> rs1(PokerCard::standardPack(),777),rs2(PokerCard::standardPack(),777);
        PokerCard c1(0),c2(0);
        std::vector<Text> l1,l2;
        auto a1=searchDeck(rs1,searchOn,[](const PokerCard& c){ return c.id()==10; },&c1,&l1);
        auto a2=searchDeck(rs2,searchOn,[](const PokerCard& c){ return c.id()==10; },&c2,&l2);
        ok=ok && a1.outcome==DeckSearchOutcome::Found && a2.outcome==DeckSearchOutcome::Found &&
                c1.id()==10 && c2.id()==10 && a1.actionConsumed && a1.shuffled &&
                rs1.size()==51 && rs2.size()==51;
        ok=ok && rs1.find([](const PokerCard& c){ return c.id()==10; })<0;
        ok=ok && l1==l2 && l1.size()==1 && a1.shuffled==a2.shuffled;
        auto r1=rs1.orderedSnapshot(),r2=rs2.orderedSnapshot();
        same=true;
        for(size_t i=0;i<r1.size();++i) same=same && r1[i].id()==r2[i].id();
        ok=ok && same;
        // The shuffle after search is deterministic from the deck's RNG state.
        Deck<PokerCard> r3(PokerCard::standardPack(),777);
        DeckRuleOptions noShuffle;
        noShuffle.allowUnorderedView=true;
        noShuffle.allowSearch=true;
        noShuffle.shuffleAfterSearch=false;
        PokerCard c3(0);
        auto a3=searchDeck(r3,noShuffle,[](const PokerCard& c){ return c.id()==10; },&c3,nullptr);
        ok=ok && a3.outcome==DeckSearchOutcome::Found && !a3.shuffled && r3.size()==51;
        // Not found: no card removed; miss may consume an action and/or shuffle.
        DeckRuleOptions miss=noShuffle;
        miss.shuffleOnSearchMiss=true;
        miss.consumeActionOnMiss=true;
        Deck<PokerCard> m1(PokerCard::standardPack(),777),m2(PokerCard::standardPack(),777);
        auto m1before=m1.orderedSnapshot();
        auto missRes=searchDeck(m1,miss,[](const PokerCard& c){ return c.id()>52; },&c3,nullptr);
        ok=ok && missRes.outcome==DeckSearchOutcome::NotFound && missRes.actionConsumed &&
                missRes.shuffled && m1.size()==52;
        m2.shuffle();
        auto m1o=m1.orderedSnapshot(),m2o=m2.orderedSnapshot();
        same=true;
        for(size_t i=0;i<m1o.size();++i) same=same && m1o[i].id()==m2o[i].id();
        ok=ok && same;
        Deck<PokerCard> m3(PokerCard::standardPack(),777);
        auto m3before=m3.orderedSnapshot();
        auto missSoft=searchDeck(m3,noShuffle,[](const PokerCard& c){ return c.id()>52; },&c3,nullptr);
        auto m3after=m3.orderedSnapshot();
        same=true;
        for(size_t i=0;i<m3before.size();++i) same=same && m3before[i].id()==m3after[i].id();
        ok=ok && missSoft.outcome==DeckSearchOutcome::NotFound && !missSoft.actionConsumed &&
                !missSoft.shuffled && same;
        // Tarot pack also works with the same template, and flip is only a
        // pile-level flag (the card identity and order do not change).
        Deck<TarotCard> td(TarotCard::majorPack(),909);
        ok=ok && td.size()==22;
        auto to=td.orderedSnapshot();
        td.flip();
        auto tf=td.orderedSnapshot();
        same=true;
        for(size_t i=0;i<to.size();++i) same=same && to[i].number()==tf[i].number();
        ok=ok && td.faceUp() && same;
        // Existing game seed streams remain unchanged for the default rules.
        Session bj0(0,42),tr0(1,42);
        ok=ok && bj0.act(StartDeal) && tr0.act(StartDeal) &&
                bj0.encode().find("WORKSHOP")==std::string::npos &&
                bj0.game().view().bottom.size()==2 && tr0.game().view().bottom.size()==8 &&
                !bj0.game().view().awaitingDeal && !tr0.game().view().awaitingDeal;
        check(ok,"18 Deck draw/shuffle/peek/find/snapshots/flip and optional search rules");
    }

    // 19: Debug views expose identities behind masked poker slots without
    // changing the normal view, game state, logs or save encoding.
    {
        bool ok=true;
        Session bj(0,42);
        bool started=bj.act(StartDeal);
        ok=ok && started;
        View normal=bj.game().view();
        std::string before=bj.encode();
        View debug=bj.game().debugView();
        ok=ok && normal.top.size()==2 && normal.top[0]>=0 && normal.top[1]==-1 &&
                normal.bottom.size()==2 && normal.debugTopIds.empty();
        ok=ok && bj.encode()==before && sameView(normal,bj.game().view());
        ok=ok && debug.top==normal.top && debug.bottom==normal.bottom &&
                debug.bottom==normal.bottom && debug.debugTopIds.size()==2 &&
                debug.debugTopIds[0]==-1 && debug.debugTopIds[1]>=0 &&
                debug.debugTopIds[1]<52 && debug.debugTopIds[1]!=debug.top[0];
        int hidden=debug.debugTopIds.size()>1 ? debug.debugTopIds[1] : -1;
        View again=bj.game().debugView();
        ok=ok && again.debugTopIds==debug.debugTopIds && bj.encode()==before;
        bool stood=bj.act(Stand);
        View revealed=bj.game().view();
        ok=ok && stood && revealed.top.size()>=2 &&
                revealed.top[1]==hidden && revealed.debugTopIds.empty();
        View revealedDebug=bj.game().debugView();
        ok=ok && revealedDebug.debugTopIds.size()==revealed.top.size();
        for(int id:revealedDebug.debugTopIds) ok=ok && id==-1;

        Session tr(1,42);
        bool trumpStarted=tr.act(StartDeal);
        ok=ok && trumpStarted;
        View tn=tr.game().view(), td=tr.game().debugView();
        std::string tb=tr.encode();
        ok=ok && tn.top.size()==8 && tn.bottom.size()==8 && tn.debugTopIds.empty();
        ok=ok && td.top==tn.top && td.bottom==tn.bottom &&
                td.debugTopIds.size()==8 && tr.encode()==tb;
        std::set<int> hiddenIds;
        size_t pairs=std::min(tn.top.size(),td.debugTopIds.size());
        for(size_t i=0;i<pairs;i++) {
            ok=ok && tn.top[i]==-1 && td.top[i]==-1 &&
                    td.debugTopIds[i]>=0 && td.debugTopIds[i]<52;
            hiddenIds.insert(td.debugTopIds[i]);
            for(int b:tn.bottom) ok=ok && td.debugTopIds[i]!=b;
        }
        ok=ok && pairs==8 && hiddenIds.size()==8 && tr.game().view().debugTopIds.empty();

        Session tar(2,42);
        bool tarotDrawn=tar.act(TarotDraw);
        ok=ok && tarotDrawn;
        View tv=tar.game().view(), tdv=tar.game().debugView();
        ok=ok && tdv.tarot.size()==1 && tv.tarot.size()==1 &&
                tdv.tarot[0].card>=0 && tdv.debugTopIds.empty() &&
                tdv.tarot[0].card==tv.tarot[0].card &&
                tdv.tarot[0].faceUp==tv.tarot[0].faceUp &&
                tdv.tarot[0].reversed==tv.tarot[0].reversed;
        check(ok,"19 Debug view reveals hidden poker ids; normal view and saves stay masked");
    }
}
