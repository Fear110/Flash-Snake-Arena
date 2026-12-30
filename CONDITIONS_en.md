# Conditions

See [all 23 entries and times](CONDITIONS.md) and [CSV](entrants.csv). Columns are ID, model, reasoning effort, coding harness, domestic rank, global rank, time of the first verified submission request, wall time to sealing, and elapsed time excluding approved pauses. Time is mm:ss. A dash means not entered or not independently verified. Coze's exact request time is missing.

One C++17 submission per entry, at most 500 KiB. The model could develop its own tools and train locally, with no outside help or internet. Grass and snow were public. Inferno was held out. Each program played two-, four- and eight-player games. Five sparring programs are included in scoring and excluded from official ranks. The domestic DeepSeek and Kimi entries are DS-CC and Kimi-KC. Changing harness involved a fresh attempt.

Entries could request submission from 45:00 and were automatically sealed at 60:00. Ling had a 491-second service interruption, reducing its active time from 55:52 to 47:41. The separate elite sparring entry had a ten-minute limit. A few compiler searches extended beyond the working directory. The available records did not establish that competitors copied another solution. Coze has incomplete records and Gemini lacks a complete source workspace comparison.

The first decision receives 2,000 ms CPU and a 4 s wall limit. Subsequent steps get 10 ms CPU and 2 s wall time. A normal timeout preserves the previous direction, discards late output and restarts a surviving player next turn. The original rulings stand. Timing, CPU load and seeds affect replaying a match with freshly executed programs. Use archived results for verification.
