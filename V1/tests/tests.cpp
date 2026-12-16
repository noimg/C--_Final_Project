#include "../src/card_game.h"
#include <cstdio>
#include <iostream>
#include <vector>
static int passed=0, total=0;
static void check(const char* name, bool ok) { ++total; std::cout<<(ok?"PASS ":"FAIL ")<<name<<"\n"; if(ok) ++passed; }
int main() {
    BlackjackGame g(123);
    check("initialization deals two cards to each player",g.playerCards().size()==2 && g.dealerCards().size()==2 && g.canHit());
    std::vector<Card> soft; soft.push_back(Card(1,Suit::Hearts)); soft.push_back(Card(7,Suit::Spades));
    check("ace boundary counts as 11 when safe",BlackjackGame::handValue(soft)==18);
    soft.push_back(Card(9,Suit::Clubs));
    check("ace is reduced to 1 to avoid bust",BlackjackGame::handValue(soft)==17);
    g.stand(); std::string status=g.status(), score=g.playerScore();
    check("invalid hit after round ends is rejected without state change",!g.hit() && g.status()==status && g.playerScore()==score);
    check("save creates a restart file",g.save("test-save.dat"));
    BlackjackGame restored(456); bool loaded=restored.load("test-save.dat");
    check("reload restores visible state",loaded && restored.playerScore()==g.playerScore() && restored.dealerScore()==g.dealerScore() && restored.status()==g.status());
    std::FILE* bad=std::fopen("bad-save.dat","w"); std::fputs("not a save",bad); std::fclose(bad);
    std::string before=restored.playerScore()+restored.status();
    check("invalid save is rejected without state change",!restored.load("bad-save.dat") && before==restored.playerScore()+restored.status());
    std::remove("test-save.dat"); std::remove("bad-save.dat");
    std::cout<<passed<<"/"<<total<<" tests passed\n"; return passed==total?0:1;
}
