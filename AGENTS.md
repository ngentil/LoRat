# For coding agents

What LoRat is, in short, with links: [llms.txt](llms.txt).

To work on this repo, follow the rules in [CLAUDE.md](CLAUDE.md). They're for any agent, not only Claude. The ones that matter most:

- Say simulated, measured or on air, whichever it really is. Never write as if LoRat is finished.
- `tests/vectors.json` fixes the pattern. Don't change it without agreeing it first.
- No real keys, places, names or addresses.
- Checks: `python -m pytest`, then `make -C firmware/pc test`.
