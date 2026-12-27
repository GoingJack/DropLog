#pragma once

#include <QJsonDocument>
#include <QJsonObject>

namespace testdata
{
// Deliberately out of order: link members through a roster, never by name or rank.
inline QByteArray match(const QByteArray &id = "demo-1")
{
    return QByteArray(R"json({
      "data":{"type":"match","id":"ID_HERE","attributes":{
        "createdAt":"2026-02-14T23:15:03.125Z","mapName":"Tiger_Main",
        "gameMode":"squad-fpp","matchType":"competitive","isCustomMatch":false}},
      "included":[
        {"type":"roster","id":"t2","attributes":{"stats":{"rank":2}},
          "relationships":{"participants":{"data":[{"id":"enemy"}]}}},
        {"type":"participant","id":"enemy","attributes":{"stats":{"playerId":"account.other","name":"Alias","kills":12}}},
        {"type":"roster","id":"t1","attributes":{"stats":{"rank":1}},
          "relationships":{"participants":{"data":[{"id":"mate"},{"id":"me"}]}}},
        {"type":"participant","id":"me","attributes":{"stats":{"name":"Alias","playerId":"account.sample",
           "assists":3,"kills":4,"DBNOs":2,"damageDealt":423.25,"headshotKills":1,"revives":2,
           "timeSurvived":1425.7,"longestKill":109.6}}},
        {"type":"participant","id":"mate","attributes":{"shardId":"steam","stats":{"name":"Echo","playerId":"account.mate","kills":2}}}
      ]
    })json")
        .replace("ID_HERE", id);
}
inline QByteArray profile()
{
    return R"json({"data":[{"id":"account.sample","attributes":{"name":"Alias"},
      "relationships":{"matches":{"data":[{"id":"demo-1"},{"id":"demo-2"},{"id":"demo-1"}]}}}]})json";
}
} // namespace testdata
