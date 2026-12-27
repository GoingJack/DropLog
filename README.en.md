# DropLog

[中文](README.md) · [MIT](LICENSE) · [Builds and tests](https://github.com/GoingJack/DropLog/actions)

A native C++17 and Qt 6 desktop app for browsing PUBG match history. The interface is in Simplified Chinese. Browse the built-in fictional profile without a key, or supply your own developer key to build a local SQLite archive.

![DropLog with a fictional profile](docs/overview.png)

## Quick start

1. Get your own key at the [developer portal](https://developer.pubg.com/). Enter it under **密钥设置** or set `PUBG_API_KEY` in the process environment. The app never writes the key to disk.
2. Pick Steam, Kakao, Xbox or PlayStation. Enter the in-game nickname and press Enter. Click **刷新** to refresh an existing profile by account ID.
3. Filter by teammate nickname, time range, map, team size, perspective, match type and result. Click a chart bar to select its match. Double-click a row to see the squad. Export the filtered rows in the current sort order with **导出 CSV**.
4. Refresh regularly. The [official API](https://documentation.pubg.com/en/making-requests.html#data-retention-period) only exposes individual matches for 14 days. Previously archived matches remain available offline. No automatic polling takes place.

The SQLite file in Qt's `AppLocalDataLocation` and exported CSVs contain unencrypted player data. Keep them private. Right-click a profile to pin or delete it. This is a personal desktop client. Do not embed or distribute a shared key. See [API key guidance](https://documentation.pubg.com/en/api-keys.html) before adapting it to a hosted service.

## Build

Install CMake 3.21+, a C++17 compiler, Qt 6.4+ Widgets, Network, Sql, the SQLite plugin and Qt Test. On Windows, add the selected Qt bin directory to PATH before running the executable or tests.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="/path/to/Qt"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

See [the Chinese guide](README.md) for Windows packaging, Linux dependencies and optional integration tests. Default tests require no credentials. New tests and reports should use fictional players only.

## License

Original code is licensed under MIT. Qt, Microsoft runtimes and game data retain their separate terms. See [third-party notices](docs/THIRD_PARTY.md) and the [API terms](https://developer.pubg.com/tos). DropLog is an independent project with no affiliation to KRAFTON or PUBG Corporation.

PUBG, PLAYERUNKNOWN’S BATTLEGROUNDS and all related logos are trademarks of PUBG Corporation or its affiliates.
