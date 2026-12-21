# Tabletop Game Workshop
*English presentation script · Approximately 7–8 minutes. Slide headings and italic cues are for rehearsal only.*

## Slide 1 — Tabletop Game Workshop

Hello everyone. Imagine you're halfway through a game of Blackjack. You switch to a tarot reading, draw a card, and then go back to Blackjack. Where did your hand go?

In Tabletop Game Workshop, it's right where you left it.

This is a Windows application built in C++11. It brings together Blackjack, a trick-taking game called Trump, and tarot readings. Today I'll use that example of switching tables to explain how the program keeps track of each game and how it can even bring your hand back after you close the application.

## Slide 2 — The Game hierarchy and its abstract base classes

*Trace the two branches starting at Game.*

Let's start with a design question. What does a tarot reading have in common with Blackjack?

Both respond to player actions, and both need to show the player what's happening. Those two jobs give us the two main functions in the abstract Game class. We call `act` to handle an action and `view` to describe the table.

Now look at the left branch. Blackjack and Trump both use a standard deck and two hands. They share that code through a second abstract class called PokerGame. Their rules are different, though. Blackjack calculates hand totals and decides when the dealer draws. Trump checks whether a player has to follow suit and determines who wins each trick.

TarotGame inherits directly from Game. It tracks one or three card positions, and when the reading ends, the result is simply “completed.” Nobody has to win or lose.

## Slide 3 — Who owns the game state?

*Follow the arrows from App down to Game.*

So what keeps that Blackjack hand alive while you're looking at tarot?

The application owns a Workshop, which lasts as long as the window stays open. Inside the Workshop, each table has its own Session. Switching tables changes just one number, the index of the active session. The Blackjack session stays in memory.

Each session owns its current game through a C++ smart pointer called a unique pointer. That gives one session sole responsibility for the game. A virtual destructor in Game makes sure the concrete object is cleaned up correctly.

Starting a new deal is different from switching tables. The session keeps the previous result in its statistics, clears the move list, and creates a fresh game.

## Slide 4 — How Session calls the right game

Let's follow one action. We're back at the Blackjack table, and I click Hit.

How does the session know what Hit means? The answer starts when the game is created. Each entry in the catalog has a factory function. For this table, the factory creates a Blackjack object and returns it through a pointer to Game.

When I click Hit, the session checks that play is still in progress. Then it calls `act` through that pointer. C++ selects the Blackjack version at runtime. That's virtual dispatch.

If Blackjack accepts the move, the session records it. Then the scene calls `view` to get a snapshot of the updated table. The scene can draw my new card without changing the game itself.

## Slide 5 — Card inheritance and the Deck template

Now let's look at the card I just drew. In Blackjack, I care about its rank and suit. In a tarot reading, I might want to know what a card means when it appears upside down.

Both card types inherit from Card, so each can report its type and name. For shuffling and drawing, we use another C++ feature, templates.

*Point to the two versions of Deck.*

The deck code is written once. A poker deck stores poker cards by value, and a tarot deck stores tarot cards the same way. When I draw from the tarot deck, I get a TarotCard back, with both meanings still available. The compiler knows which type I'll get before the program runs.

## Slide 6 — The rendering classes share a drawing layer

What happens on screen as a card moves across the table?

Paint handles basic drawing. Stage builds on Paint and adds shared controls and input handling. Then each scene decides where things go. Blackjack and Trump share a scene, TarotScene arranges the spread, and MenuScene handles pages like history and settings.

Here's a useful distinction. Drawing a card from the deck is one game action. Showing it travel across the screen can take many redraws. Each redraw creates a temporary scene, while the session keeps the same game alive. So the move log records the draw once, regardless of the animation speed.

## Slide 7 — How Workshop restores a saved game

Now let's close the application and come back tomorrow. How can we get exactly the same hand back?

*Pause briefly after each of the three steps.*

First, the Workshop saves which table was active. For each session, it saves the game, the mode, previous results, the shuffle seed, and the accepted moves. The seed is the starting value that lets us reproduce the shuffle.

Second, the program builds a temporary Workshop. With the same seed and the same shuffle algorithm, it gets the same deck order. It then replays the moves through the same `act` function we saw earlier. In Blackjack, that includes the initial deal and my decision to hit.

Third, the program checks the reconstructed state against the saved data, including the checksum. Only after all the checks pass does it replace the live tables. If a move is illegal or the file fails verification, the current tables stay intact.

## Slide 8 — Where a new game fits

To finish, let's imagine adding a fourth game. The first question I'd ask is, “Does it use a standard deck and two hands?”

If so, I can build on PokerGame and focus on the new rules and scoring. If the game needs a different layout, I can inherit directly from Game, as TarotGame does.

Either way, I implement `act` and `view` and register a factory in the catalog. A new layout may also need extra information in View and its own scene.

That brings us back to the Blackjack hand we started with. The game knows what Hit means. The session remembers what we did. And the scene shows us the result. Keeping those responsibilities separate is what lets three very different tables share one application.

Thank you for listening. I'm happy to take questions.

