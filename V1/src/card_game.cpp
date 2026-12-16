#include "card_game.h"
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

std::string Card::label() const {
    static const char* suits[] = {"C", "D", "H", "S"};
    static const char* faces[] = {"", "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};
    if (rank < 1 || rank > 13) return "?";
    return std::string(faces[rank]) + suits[static_cast<int>(suit)];
}

Deck::Deck(unsigned int seed) {
    for (int s = 0; s < 4; ++s)
        for (int r = 1; r <= 13; ++r) cards_.push_back(Card(r, static_cast<Suit>(s)));
    if (seed) std::srand(seed);
    else std::srand(static_cast<unsigned int>(std::time(0)));
    shuffle();
}
void Deck::shuffle() { std::random_shuffle(cards_.begin(), cards_.end()); }
bool Deck::empty() const { return cards_.empty(); }
std::size_t Deck::remaining() const { return cards_.size(); }
bool Deck::draw(Card& card) {
    if (cards_.empty()) return false;
    card = cards_.back(); cards_.pop_back(); return true;
}

BlackjackGame::BlackjackGame(unsigned int seed) : deck_(seed), finished_(true) {
    newRound();
}
std::string BlackjackGame::title() const { return "Twenty-One"; }
std::string BlackjackGame::status() const { return status_; }
std::vector<Card> BlackjackGame::playerCards() const { return player_; }
std::vector<Card> BlackjackGame::dealerCards() const { return dealer_; }
int BlackjackGame::handValue(const std::vector<Card>& hand) {
    int total = 0, aces = 0;
    for (std::size_t i = 0; i < hand.size(); ++i) {
        int r = hand[i].rank;
        if (r == 1) { total += 11; ++aces; }
        else total += (r >= 10 ? 10 : r);
    }
    while (total > 21 && aces > 0) { total -= 10; --aces; }
    return total;
}
std::string BlackjackGame::playerScore() const { std::ostringstream s; s << handValue(player_); return s.str(); }
std::string BlackjackGame::dealerScore() const { std::ostringstream s; s << handValue(dealer_); return s.str(); }
bool BlackjackGame::canHit() const { return !finished_; }
bool BlackjackGame::canStand() const { return !finished_; }
bool BlackjackGame::dealOne(std::vector<Card>& hand) { Card c; if (!deck_.draw(c)) return false; hand.push_back(c); return true; }
void BlackjackGame::newRound() {
    player_.clear(); dealer_.clear();
    if (deck_.remaining() < 15) deck_ = Deck();
    finished_ = false; status_ = "Your turn - hit or stand.";
    dealOne(player_); dealOne(dealer_); dealOne(player_); dealOne(dealer_);
    if (handValue(player_) == 21) { finished_ = true; status_ = handValue(dealer_) == 21 ? "Push - both have 21." : "Blackjack! You win."; }
}
bool BlackjackGame::hit() {
    if (!canHit()) return false;
    if (!dealOne(player_)) return false;
    if (handValue(player_) > 21) { finished_ = true; status_ = "Bust - dealer wins."; }
    else if (handValue(player_) == 21) resolve();
    return true;
}
bool BlackjackGame::stand() { if (!canStand()) return false; resolve(); return true; }
void BlackjackGame::resolve() {
    while (handValue(dealer_) < 17) if (!dealOne(dealer_)) break;
    finished_ = true;
    int p = handValue(player_), d = handValue(dealer_);
    if (p > 21) status_ = "Bust - dealer wins.";
    else if (d > 21 || p > d) status_ = "You win!";
    else if (p == d) status_ = "Push - it's a tie.";
    else status_ = "Dealer wins.";
}
bool BlackjackGame::save(const std::string& path) const {
    std::ofstream out(path.c_str()); if (!out) return false;
    out << "CARD_SIM 1\n" << finished_ << "\n" << status_ << "\n";
    out << player_.size() << "\n"; for (std::size_t i=0;i<player_.size();++i) out << player_[i].rank << ' ' << static_cast<int>(player_[i].suit) << '\n';
    out << dealer_.size() << "\n"; for (std::size_t i=0;i<dealer_.size();++i) out << dealer_[i].rank << ' ' << static_cast<int>(dealer_[i].suit) << '\n';
    return out.good();
}
bool BlackjackGame::load(const std::string& path) {
    std::ifstream in(path.c_str()); if (!in) return false;
    std::string magic; int version, done; std::string msg; std::vector<Card> p,d; std::size_t n;
    if (!(in >> magic >> version) || magic != "CARD_SIM" || version != 1) return false;
    if (!(in >> done)) return false;
    in.ignore(10000, '\n'); if (!std::getline(in, msg) || !(in >> n)) return false;
    if (n > 52) return false;
    for (std::size_t i=0;i<n;++i) { int r,s; if (!(in>>r>>s) || r<1 || r>13 || s<0 || s>3) return false; p.push_back(Card(r,static_cast<Suit>(s))); }
    if (!(in>>n) || n>52) return false;
    for (std::size_t i=0;i<n;++i) { int r,s; if (!(in>>r>>s) || r<1 || r>13 || s<0 || s>3) return false; d.push_back(Card(r,static_cast<Suit>(s))); }
    if (p.size()<2 || d.size()<2 || done<0 || done>1 || msg.size()>200) return false;
    player_.swap(p); dealer_.swap(d); finished_ = done != 0; status_.swap(msg); return true;
}
