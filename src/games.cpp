#include "table.h"
#include <algorithm>
namespace cards {
int points(const PokerHand& hand) {
    int sum=0;
    bool ace=false;
    for(PokerCard c:hand) {
        sum+=std::min(c.rank(),10);
        ace=ace || c.rank()==1;
    }
    return sum+(ace && sum<=11 ? 10 : 0);
}
static Text score(const PokerHand& h) { return to_wstring(points(h))+L" 点"; }

class Blackjack : public PokerGame {
    bool dealt_=false;
    void finish() {
        events.push_back(L"庄家亮出 "+cpu[1].name());
        while(points(player)<=21 && points(cpu)<17) {
            cpu.push_back(deck.draw());
            events.push_back(L"庄家补牌 "+cpu.back().name());
        }
        if(points(player)>21) events.push_back(L"你爆牌了");
        if(points(cpu)>21) events.push_back(L"庄家爆牌了");
        compare(points(player)>21 ? 0 : points(player),points(cpu)>21 ? 0 : points(cpu));
    }
    void dealHand() {
        for(int i=0;i<2;++i) {
            player.push_back(deck.draw());
            cpu.push_back(deck.draw());
        }
        events.push_back(L"双方各发两张牌");
        events.push_back(L"庄家明牌 "+cpu[0].name());
        events.push_back(L"你的起手牌 "+player[0].name()+L"  "+player[1].name());
        if(points(player)==21 || points(cpu)==21) {
            events.push_back(L"起手 21 点，直接结算");
            events.push_back(L"庄家亮出 "+cpu[1].name());
            compare(points(player),points(cpu));
        }
        dealt_=true;
    }
public:
    explicit Blackjack(uint32_t seed) : PokerGame(seed) {}
    bool act(int code) override {
        if(!dealt_) {
            if(code!=StartDeal) return false;
            dealHand();
            return true;
        }
        if(outcome!=Playing) return false;
        if(code==Hit) {
            player.push_back(deck.draw());
            events.push_back(L"你要了 "+player.back().name()+L"  ·  "+score(player));
            if(points(player)<21) return true;
        } else if(code==Stand) events.push_back(L"你在 "+score(player)+L"停牌");
        else return false;
        finish();
        return true;
    }
    View view() const override {
        if(!dealt_) {
            View v;
            v.awaitingDeal=true;
            v.buttons={{StartDeal,L"开始发牌"}};
            v.opponent=L"庄家";
            v.banner=L"B L A C K J A C K";
            v.hint=L"点击开始发牌，看看这一局的起手牌";
            v.status=L"等待发牌";
            v.stock=L"余牌 52";
            return v;
        }
        bool open=outcome==Playing;
        View v=hands(open,true);
        v.opponent=L"庄家";
        v.topScore=open ? to_wstring(points({cpu.front()}))+L" + ?" : score(cpu);
        v.bottomScore=score(player);
        v.banner=L"B L A C K J A C K";
        v.hint=L"庄家在 17 点及以上停牌";
        v.stock=L"余牌  "+to_wstring(deck.size());
        v.status=open ? L"轮到你了" : L"你 "+score(player)+L"   ·   庄家 "+score(cpu);
        if(open) v.buttons={{Hit,L"要牌"},{Stand,L"停牌"}};
        return v;
    }
    View debugView() const override { return debugHands(view()); }
};

bool beats(PokerCard reply,PokerCard lead,int trump) {
    return reply.suit()==lead.suit() ? reply.high()>lead.high() : reply.suit()==trump;
}
static bool legal(const PokerHand& hand,PokerCard c,int suit) {
    if(c.suit()==suit) return true;
    for(PokerCard h:hand) if(h.suit()==suit) return false;
    return true;
}
static int take(PokerHand& h,size_t index) {
    int id=h[index].id();
    h.erase(h.begin()+index);
    return id;
}
class Trump : public PokerGame {
    int marker=-1;
    int mine=0, theirs=0, round=1;
    int myCard=-1, otherCard=-1;
    bool iLead=true;
    bool dealt_=false;
    int trumpSuit() const { return marker/13; }
    // Lowest winning reply, otherwise save high cards and trumps.
    int cost(PokerCard c) const {
        int value=c.high()+(c.suit()==trumpSuit()?20:0);
        if(myCard>=0 && beats(c,PokerCard(myCard),trumpSuit())) value-=50;
        return value;
    }
    void playCpu() {
        size_t best=cpu.size();
        for(size_t i=0;i<cpu.size();++i) {
            if(myCard>=0 && !legal(cpu,cpu[i],PokerCard(myCard).suit())) continue;
            if(best==cpu.size() || cost(cpu[i])<cost(cpu[best])) best=i;
        }
        otherCard=take(cpu,best);
        events.push_back((myCard<0 ? L"电脑先出 " : L"电脑跟出 ")+PokerCard(otherCard).name());
    }
    bool allowed(PokerCard c) const {
        return myCard<0 && (otherCard<0 || legal(player,c,PokerCard(otherCard).suit()));
    }
    void dealHand() {
        marker=deck.draw().id();
        for(int i=0;i<8;++i) {
            player.push_back(deck.draw());
            cpu.push_back(deck.draw());
        }
        std::sort(player.begin(),player.end(),[](PokerCard a,PokerCard b) {
            return a.suit()==b.suit()? a.high()<b.high() : a.suit()<b.suit();
        });
        events.push_back(L"翻开 "+PokerCard(marker).name()+L"，此花色为王牌");
        events.push_back(L"双方各发八张牌");
        events.push_back(L"第一轮由你先出");
        dealt_=true;
    }
public:
    explicit Trump(uint32_t seed) : PokerGame(seed) {}
    bool act(int code) override {
        if(!dealt_) {
            if(code!=StartDeal) return false;
            dealHand();
            return true;
        }
        if(outcome!=Playing) return false;
        if(myCard>=0) {
            if(code!=Next) return false;
            myCard=otherCard=-1;
            ++round;
            if(!iLead) playCpu();
            return true;
        }
        size_t i=0;
        while(i<player.size() && player[i].id()!=code) ++i;
        if(i==player.size() || !allowed(player[i])) return false;
        myCard=take(player,i);
        events.push_back((iLead ? L"你先出 " : L"你跟出 ")+PokerCard(myCard).name());
        if(iLead) playCpu();
        PokerCard a(myCard), b(otherCard);
        iLead=iLead ? !beats(b,a,trumpSuit()) : beats(a,b,trumpSuit());
        int bonus=round==8?2:1;
        (iLead?mine:theirs)+=bonus;
        events.push_back(L"第 "+to_wstring(round)+(iLead?L" 轮你得 ":L" 轮电脑得 ")+to_wstring(bonus)+L" 分");
        if(round==8) compare(mine,theirs);
        return true;
    }
    View view() const override {
        if(!dealt_) {
            View v;
            v.awaitingDeal=true;
            v.buttons={{StartDeal,L"开始发牌"}};
            v.opponent=L"电脑";
            v.banner=L"王牌争夺";
            v.hint=L"点击开始发牌，翻开指示牌并领取八张手牌";
            v.status=L"等待发牌";
            v.stock=L"指示牌";
            return v;
        }
        View v=hands(true,false);
        v.opponent=L"电脑";
        v.topScore=to_wstring(theirs)+L" 分";
        v.bottomScore=to_wstring(mine)+L" 分";
        v.trump=marker;
        v.stock=L"指示牌";
        v.left=myCard;
        v.right=otherCard;
        v.banner=L"第 "+to_wstring(round)+L" / 8 轮";
        v.hint=round==8 ? L"决胜轮计 2 分" : L"每轮 1 分，末轮 2 分";
        if(myCard>=0) {
            v.status=iLead ? L"你赢下这一轮" : L"电脑赢下这一轮";
            if(outcome==Playing) v.buttons={{Next,L"下一轮"}};
        } else {
            for(PokerCard c:player) v.canPlay.push_back(allowed(c));
            v.status=iLead ? L"你先出，点击一张手牌" : L"请跟花色，缺门可任出";
        }
        return v;
    }
    View debugView() const override { return debugHands(view()); }
};

class TarotGame : public Game {
    struct Slot {
        int card=-1;
        bool reversed=false;
        bool revealed=false;
    };
    Deck<TarotCard> deck;
    std::mt19937 orientation;
    int spread_;
    std::vector<Slot> slots_;
    int count() const { return spread_==0 ? 1 : 3; }
public:
    explicit TarotGame(uint32_t seed,int mode=0)
        : deck(TarotCard::majorPack(),seed),orientation(seed^0x9e3779b9u),spread_(mode) {
        if(mode<0 || mode>1) throw std::invalid_argument("TarotGame mode");
        slots_.resize(count());
        events.push_back(L"22 张大阿卡纳已洗好");
    }
    bool act(int code) override {
        if(outcome!=Playing) return false;
        if(code==TarotDraw) {
            for(const Slot& s:slots_) if(s.card>=0) return false;
            for(Slot& s:slots_) {
                TarotCard c=deck.draw();
                s.card=c.number();
                s.reversed=(orientation()&1u)!=0;
                s.revealed=false;
            }
            events.push_back(spread_==0 ? L"抽出一张牌，背面朝上" : L"抽出三张牌，背面朝上");
            return true;
        }
        if(code==TarotReveal) {
            size_t i=0;
            while(i<slots_.size() && (slots_[i].card<0 || slots_[i].revealed)) ++i;
            if(i==slots_.size()) return false;
            slots_[i].revealed=true;
            bool all=true;
            for(const Slot& s:slots_) if(s.card<0 || !s.revealed) all=false;
            if(all) outcome=Completed;
            TarotCard c(slots_[i].card);
            Text event=L"翻开 ";
            if(spread_==1) {
                static const wchar_t* position[]={L"过去",L"现在",L"未来"};
                event+=Text(position[i])+L" · ";
            }
            event+=c.name()+(slots_[i].reversed?L"（逆位）":L"（正位）")+
                   L" · "+(slots_[i].reversed?c.reversedMotto():c.motto());
            events.push_back(event);
            return true;
        }
        return false;
    }
    View view() const override {
        View v;
        bool drawn=false,all=true;
        for(const Slot& s:slots_) {
            v.tarot.push_back({s.card,s.revealed,s.reversed});
            if(s.card>=0) drawn=true;
            if(s.card<0 || !s.revealed) all=false;
        }
        v.banner=spread_==0 ? L"单张指引" : L"过去 / 现在 / 未来";
        v.stock=L"大阿卡纳  ·  22 张";
        if(!drawn) {
            v.status=L"静下心来";
            if(spread_==0) {
                v.hint=L"从 22 张大阿卡纳中抽取一张，读一读它的关键词。";
                v.buttons={{TarotDraw,L"抽取一张"}};
            } else {
                v.hint=L"抽三张，依次读一读它们的指引。";
                v.buttons={{TarotDraw,L"抽取三张"}};
            }
        } else if(!all) {
            v.status=L"牌已抽出";
            if(spread_==0) {
                v.hint=L"翻开它，看看此刻的回应。";
                v.buttons={{TarotReveal,L"翻开"}};
            } else {
                v.hint=L"按顺序翻开下一张，看看此刻的回应。";
                v.buttons={{TarotReveal,L"翻开下一张"}};
            }
        } else {
            if(spread_==0) {
                bool reversed=slots_[0].reversed;
                v.status=reversed?L"已翻开 · 逆位":L"已翻开 · 正位";
                v.hint=reversed?L"逆位提醒：先看见阻碍，再决定如何调整。":
                                 L"把它当作一面镜子，留意第一个念头。";
            } else {
                v.status=L"三张牌已翻开";
                v.hint=L"把三张牌连成一段话，留意它们之间的顺序。";
            }
        }
        return v;
    }
};

template<class T>
static std::unique_ptr<Game> create(uint32_t seed,int) {
    return std::unique_ptr<Game>(new T(seed));
}
static std::unique_ptr<Game> createTarot(uint32_t seed,int mode) {
    return std::unique_ptr<Game>(new TarotGame(seed,mode));
}
const std::vector<Rules>& catalog() {
    static const std::vector<Rules> list={
        {"blackjack",L"21 点",L"BLACKJACK",L"与庄家比点数，别超过 21 点",L"21",{
          L"目标是比庄家更接近 21 点，超过 21 点即输。",
          L"J、Q、K 各算 10 点。A 自动按 1 或 11 点计算。",
          L"任一方起手 21 点立即结算，双方都是则平局。",
          L"点击「要牌」再拿一张，达到 21 点自动停牌。",
          L"停牌后庄家补至至少 17 点，未爆牌且同点则平局。"
        },1,create<Blackjack>},
        {"trump",L"王牌争夺",L"TRUMP",L"跟花色、抢王牌，八轮定胜负",L"♠",{
          L"双方各持八张牌，左侧明牌的花色为王牌。",
          L"首轮你先出，之后由上轮赢家先出。点击手牌出牌。",
          L"有同花色必须跟，缺门可任出。暗色手牌不可出。",
          L"王牌胜非王牌，同花比大小（A 最大，2 最小）。",
          L"异花且都非王牌时先出者赢。每轮 1 分，末轮 2 分。",
          L"八轮后总分高者获胜。桌面左边是你，右边是电脑。"
        },1,create<Trump>},
        {"tarot",L"塔罗指引",L"TAROT",L"抽一张大阿卡纳，收听此刻的指引",L"✦",{
          L"22 张大阿卡纳各有星徽与三个关键词，两种牌阵可切换。",
          L"「单张指引」：点击「抽取一张」，再点击「翻开」阅读牌面。",
          L"「过去 / 现在 / 未来」：点击「抽取三张」，按顺序逐张翻开。",
          L"三张牌连成一段话，留意它们之间的顺序与呼应。",
          L"「再抽一张」会重新洗牌；牌阵模式与结果可存档与重放。"
        },2,createTarot}
    };
    return list;
}
}
