# PUBG 战绩工具调研

调研日期为 2026 年 12 月 27 日，范围为《PUBG: BATTLEGROUNDS》端游和主机版。按产品网站、商店说明、帮助中心和官方 API 文档比较功能，不把官网列名当作全平台可用、数据完整或仍在维护的证明。

## 按需求选工具

| 工具 | 主要入口 | 最适合做什么 | 使用时要留意 |
| --- | --- | --- | --- |
| [小黑盒](https://apps.apple.com/cn/app/id1244505010) | 中文移动端 | 在多游戏社区内查《绝地求生》战绩，兼顾好友、组队与资讯 | 商店说明未承诺 PUBG 逐局保留时长 |
| [OP.GG](https://op.gg/zh-cn/pubg) | 中文网页 | 搜昵称、收藏玩家、看排行和分赛季统计 | [帮助中心](https://help.op.gg/hc/en-us/articles/31091608033305-Checking-past-PUBG-season-records)区分赛季汇总与逐局详情，后者只覆盖当前和上一赛季 |
| [DAK.GG](https://dak.gg/pubg) | 网页 | 从总览切到最近对局，选择平台后按需更新 | [对局页示例](https://dak.gg/pubg/profile/steam/PUBG_LGY/pc-2018-03/matches/2)展示了刷新和最后更新时间。没有用示例页推断全站保留期限 |
| [PUBG Tracker](https://tracker.gg/PUBG) | 网页 | 对照全球、地区榜单或好友表现，查看单场报告 | [产品说明](https://tracker.gg/articles/battlegrounds-goes-free-to-play-pubg-tracker-launches-on-same-day)也介绍了生涯和赛季维度 |
| [PUBG Lookup](https://pubglookup.com/) | 网页、移动设备 | 深挖伤害、击杀、武器使用和分享胜局 | 依据 [PUBG 开发者目录](https://developer.pubg.com/featured_apps?locale=en)归纳，未实测其登录流程 |
| [Statsly](https://overwolf.com/app/luffygg-statsly) | Overwolf 桌面端 | 汇集多款游戏的赛后时间线、击杀、助攻和生存信息 | 商店标注含广告，依赖 Overwolf |
| [pubg.sh](https://pubg.sh/about) | 开源网页应用 | 通过二维地图回放跟踪个人或小队，调节播放速度，导入和导出比赛 | 适合回答“怎么打的”。页面的功能日志不能证明每张新地图都已适配 |
| [PUBG Report](https://pubg.report/) | 网页 | 找到与比赛相关的主播反应和直播片段 | 依赖可匹配的视频，无法代替逐局统计表 |

临时查一位玩家可以先看 OP.GG。想复盘跑圈与交火路线适合用 pubg.sh。想在自己的电脑上积累长期样本、筛选和谁组队时胜率更高，再导入表格继续分析，是 DropLog 的主要使用场景。

## 设计取舍

1. **先看到结果。** 单局列表与详情同屏。宽度不足时可双击一行。按最近击杀柱形图定位高光局，点击表头比较排名、伤害与生存时长。
2. **统计口径可验证。** 同队、表现、地图、模式和日期筛选共同决定上方摘要和 CSV 的行集。助攻与击倒独立展示。界面显示场均击杀，不用“击杀除以场数”冒充 K/D。
3. **用户自己保存。** 每场成功解析后立即写入 SQLite。关闭工具无需后台任务。新用户只能拉取官方仍可用的明细，经常刷新可以逐步积累个人档案。超过保留窗口且从未同步的对局无法补录。
4. **收集最少的数据。** 搜索由用户发起。应用只保存目标玩家与同队摘要，不缓存全场参赛者、直播视频或完整遥测。每个使用者自行配置开发者凭据，不随程序分发共享密钥。
5. **明确边界。** 当前版不做实时对局监控、段位榜、账号托管、视频回放或对局遥测下载。没有查询到数据不代表玩家从未比赛，刚结束的比赛可能仍在处理。

## 与官方接口的关系

- [数据保留说明](https://documentation.pubg.com/en/making-requests.html#data-retention-period)规定玩家接口的比赛记录可回溯 14 天。赛季统计接口附带的对局 ID 最多 32 条。两者不能混用。
- [查询流程](https://documentation.pubg.com/en/getting-started.html)先从玩家接口获得稳定账号 ID 和比赛 ID，再取单场比赛。第三方服务历史窗口各不相同，不能据此推断官方允许回查同样的时长。
- [限流规则](https://documentation.pubg.com/en/rate-limits.html)对开发密钥默认每分钟限制 10 次。比赛详情和遥测另计，工具限制下载并发为 3，并跳过已归档的比赛。
- [官方 FAQ](https://developer.pubg.com/faq)允许为应用保留已取得的数据，并限制以这些数据建立竞争性 API。产品应遵守 [开发者条款](https://developer.pubg.com/tos)，不汇集无关玩家的全量数据。

DropLog 是独立项目。PUBG, PLAYERUNKNOWN’S BATTLEGROUNDS and all related logos are trademarks of PUBG Corporation or its affiliates.
