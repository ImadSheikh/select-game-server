# 🎮 Guess The Number - TCP Multiplayer Game Server

A real-time multiplayer number guessing game implemented in **C using TCP sockets and `select()`**.  
The server supports multiple concurrent players, non-blocking I/O, and dynamic game rounds.

---

## 🚀 Features

- 🧑‍🤝‍🧑 Multiple concurrent TCP clients
- ⚡ Non-blocking I/O using `select()`
- 🎯 Random number guessing game logic
- 🔄 Automatic game reset after a win
- 📢 Real-time broadcast messages to all players
- 🔌 Handles client join / disconnect dynamically
- 🛑 Graceful shutdown with `CTRL + C`

---

## 📦 Build

Compile the server using:

```bash
gcc gameServer.c -o server