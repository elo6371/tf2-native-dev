# map-geometry-lighting 复核（2026-12-03，集成二进制）

> 结论：`MAP-GEOMETRY-LIGHTING=FAIL failed=16`，**15/16 与旧二进制 a4089a62 一致**；无真实产品回归证据。8 条是陈旧帧/cull 参考（合并渲染/默认值引起，需所有者接受后归因重钉），8 条是缺录像/仪器缺陷。不重钉。

## 工具/输入

- 二进制 `native/build-nmake/tf2_demo_native.exe` sha256 `b240b35e…`（0ba34378 构建；HEAD 之后只有 docs/registry 提交，二进制未变）。
- 仅 2/5 地图可测：pl_odyssey、koth_bagel_rc12 缺录像；cp_sunshine 的 camera2 指向缺失录像；snakewater 与 bagel11 实际跑。
- 门禁改写了自有 34 个 tracked 输出（evidence/t62-map-axes/），未改 pin/camera 输入。

## 分类

### (a) 陈旧帧/cull 参考（合并渲染/默认值，非本轮回归）

| # | FAIL | 归因 |
|---|---|---|
| 1/2 | snw p1 画面移动 / cull 参考移动 | 11-16 后的渲染/刷模型改动（`ff79365b` 等）+ 12-02 默认值 |
| 3/5 | snw p2 同上 | 同上 |
| 10/12 | bagel11 p1 同上 | 同上 + 12-02 默认值（第一人称/脚部/手势）与 A13/A15/A16 |
| 13/15 | bagel11 p2 同上 | 同上 |

对照保留的 a4089a62 帧：snw/p2 与 bagel11/p2 的 flat/sky/none 逐字节一致；bagel11/p1 只差 2233 px；纹理差来自实体/viewmodel 像素。静态几何、光照账户、G4–G7、暗区账户均 PASS。

### (b) 真实产品回归

无。唯一候选「GPU cull removes 0」在 a4089a62 上已存在、先于本轮、且不改变可见画面；属于死掉的门禁前提，需裁决，不是渲染回归。

### (c) 缺输入/仪器缺陷

| # | FAIL | 机制 |
|---|---|---|
| 4 | snw p2 oracle 点 706,230 | lattice 只认模态平涂色；墙被画成 2× 平涂色，被判空；winder 修复只改 `drawn=` 不改判定 |
| 6/16 | P1-2a cull coverage=0 | viewer-winding cull 后缓冲中已无背面；断言前提失效（旧二进制同样 0） |
| 7/9 | pl_odyssey / koth_bagel_rc12 录像缺失 | 主机缺文件 |
| 8 | cp_sunshine camera2 指向不同（且缺失）的录像 | 需重指到 camera.txt 的同一录像 |
| 11 | bagel11/p1 未采到空像素（empty_alloff=149） | 149 个空像素都在 `MIN_COMPONENT=400` 以下，新出现 |
| 14 | bagel11/p2 退化位姿（全帧一色） | 相机2 tick 12000 位于平面内；旧二进制相同 |

## 后续动作（不重钉）

1. 恢复三份缺录像（或重指 cp_sunshine camera2），让 5/5 地图可测。
2. 修三个仪器：2× 平涂/非世界像素不算空；低于 400 的空组件仍采样；P1-2a 在 GPU cull 归零后重定义。
3. 所有者接受合并画面/默认漂移后，再按归因重钉 8 条帧/cull 参考。
