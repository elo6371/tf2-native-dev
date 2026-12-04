# item1 harness v3 就绪（存档，11-27 窗口用）

- 脚本：.scratch/a1d/a1d3-item1-run-v3.sh，299 行，sha256 6da77276a250a8a8abf6f4a793fc90c615c99acaa94ca0f10b1bd499f91ddda5，bash -n OK；patch 未动 9eb6708c…；T62-2 v3 未动。
- --self-test：8 条（baseline ok/bad、mutation red/silent、negctl-fixed pass/mismatch、negctl-unpatched red/green）全 OK，SELFTEST=PASS；仅读不构建。
- 旧 trace 复算：frame-64161 summary 尾行 checked=96 mismatched=0 unverified=0 overlayChecked=2 overlayMismatched=0 overlayUnverified=0 → baseline=ok；mut-rowshash mismatched=96 → mutation=ok；反例喂入均 bad。
- 修法：① negctl 注入改 g_tracedRowsHashes.back().overlayRowsHash = 0u;（anchor 命中=1，HEAD 与 patched 均验）；② awk 的 dir 传 cygpath -m（旧写法报 fatal: cannot redirect to '/d/...'，解释 12:47/12:48 两帧目录空），err 存 awk.err，summary 空即 SUMMARY-EXTRACT-FAIL exit 5；③ 判据改为 baseline mismatched=0/overlayMismatched=0、变异臂 mismatched>0、negctl overlayMismatched>0；④ 每臂 >64MB trace 抽 summary 后 gzip -1 存档记 sha；⑤ 默认 COMMIT-DEFERRED，--commit 才提交。
- 未验项：注入后 MSVC 编译性（今日禁构建），11-27 窗口 build rc=0 即证。
- 参考帧 sha 与本轮一致：64161=2892cc3a…、26866=1fa0a68d…。
