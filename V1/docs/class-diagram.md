# Responsibility diagram

```mermaid
classDiagram
    class Card
    class Deck
    class ICardGame
    class BlackjackGame
    class Win32Window
    Deck --> Card : stores / draws
    BlackjackGame --> Deck : owns
    BlackjackGame --> Card : hands
    BlackjackGame ..|> ICardGame : implements
    Win32Window --> ICardGame : calls interface
```
