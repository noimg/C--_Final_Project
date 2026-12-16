#ifndef CARD_GAME_H
#define CARD_GAME_H

#include <string>
#include <vector>

enum class Suit { Clubs, Diamonds, Hearts, Spades };

struct Card {
    int rank; // 1 = Ace, 11-13 = Jack/Queen/King
    Suit suit;
    Card(int r = 1, Suit s = Suit::Spades) : rank(r), suit(s) {}
    std::string label() const;
};

class Deck {
public:
    explicit Deck(unsigned int seed = 0);
    void shuffle();
    bool empty() const;
    std::size_t remaining() const;
    bool draw(Card& card);
private:
    std::vector<Card> cards_;
};

// Shared host contract: another card game can provide its own state, actions,
// and persistence without changing the desktop window.
class ICardGame {
public:
    virtual ~ICardGame() {}
    virtual std::string title() const = 0;
    virtual std::string status() const = 0;
    virtual std::vector<Card> playerCards() const = 0;
    virtual std::vector<Card> dealerCards() const = 0;
    virtual std::string playerScore() const = 0;
    virtual std::string dealerScore() const = 0;
    virtual bool canHit() const = 0;
    virtual bool canStand() const = 0;
    virtual void newRound() = 0;
    virtual bool hit() = 0;
    virtual bool stand() = 0;
    virtual bool save(const std::string& path) const = 0;
    virtual bool load(const std::string& path) = 0;
};

class BlackjackGame : public ICardGame {
public:
    explicit BlackjackGame(unsigned int seed = 0);
    std::string title() const;
    std::string status() const;
    std::vector<Card> playerCards() const;
    std::vector<Card> dealerCards() const;
    std::string playerScore() const;
    std::string dealerScore() const;
    bool canHit() const;
    bool canStand() const;
    void newRound();
    bool hit();
    bool stand();
    bool save(const std::string& path) const;
    bool load(const std::string& path);
    static int handValue(const std::vector<Card>& hand);
private:
    Deck deck_;
    std::vector<Card> player_, dealer_;
    std::string status_;
    bool finished_;
    bool dealOne(std::vector<Card>& hand);
    void resolve();
};

#endif
