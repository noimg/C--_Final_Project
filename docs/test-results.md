# Test record

| Case | Starting state | Input | Expected | Actual | Result |
|---|---|---|---|---|---|
| Initialization | New `BlackjackGame(123)` | Construct | 2 player + 2 dealer cards, Hit enabled | As expected | PASS |
| Ace boundary | A, 7 | Calculate | 18 | 18 | PASS |
| Ace adjustment | A, 7, 9 | Calculate | 17, no bust | 17 | PASS |
| Rejection | Finished round | Hit | Reject; status/score unchanged | Unchanged | PASS |
| Save | Finished round | Save | File created | Created | PASS |
| Restart/reload | Fresh game | Load file | Hand and status restored | Restored | PASS |
| Invalid input | Valid game | Load malformed file | Reject; state unchanged | Unchanged | PASS |
