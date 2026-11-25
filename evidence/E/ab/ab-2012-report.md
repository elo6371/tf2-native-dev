# World-material A/B 补拍结果（2026-11-25 20:12–20:14）

结论：**AB = IDENTICAL**（tick 0，两 exe 四帧逐字节相同，三组 cmp 全等，trace 四臂逐行相同）。
**provenance 更正（20:22）**：两 exe 都是在 t117-merge **脏树**上构建的（含 A1d-1 在途代码），差异只有 bsp_map.cpp 的 SURF_* 命名重构；不是"干净 106945cc / 干净 197ec7f2"构建。

## 构建来源（provenance）
目录：**D:/TF2_Native_Worktrees/t117-merge**（共享工作区，不是 E 的 t108-materials）。
构建时树状态（window.log:19，HEAD=18c9ec67）：
\`\`\`
M  native/cmake/tf2-product.cmake
M  native/include/entity_model.h          (+17)
M  native/include/native_renderer.h       (+14)
A  native/src/anim_trace.cpp
M  native/src/entity_overlay.cpp          (+6/-3)
MM native/src/main.cpp                    (+96/-26，含 4 处 overlayMatch=)
M  native/src/native_renderer_overlay.cpp (+21/-4)
?? native/build-a1d/
\`\`\`
命令（run-window.sh:102-127）：
\`\`\`
git -C t117-merge checkout 106945cc -- native/src/bsp_map.cpp
( cd t117-merge && bash tools/lockrun.sh t108-materials-ab -- bash build-target.sh tf2_demo_native )
cp t117-merge/native/build-nmake/tf2_demo_native.exe -> .scratch/ab/exe-before/tf2_demo_native.exe
git -C t117-merge checkout 197ec7f2 -- native/src/bsp_map.cpp
( 同一 build 命令 ) -> .scratch/ab/exe-after/tf2_demo_native.exe
\`\`\`
证据：两 exe 均 **3,773,952 字节**、均含 **overlayMatch= ×4**（A1d-1 字符串）；.scratch/ab/branch-*.exe 与 c06138e4 均 0 命中。即两臂都带同一份 A1d-1 在途代码，A1d-1 在两臂是**常量**，不构成对"命名-only 无像素变化"的混淆。
补充：.scratch/ab/branch-before/branch-after（89b07c75/be385113，3,743,744 B，overlayMatch=0）是 t108-materials 干净树构建，但对应 d5d764d8/ec492f82，不是本 A/B 的 merge 对。
若 A 的 exe-a1d 与 af936292 同 sha，说明其构建输入与 t117-merge 脏树一致（待 A 确认其构建目录与命令）。

## 身份
| 臂 | exe | sha256 | 源码输入 |
|---|---|---|---|
| before (A) | .scratch/ab/exe-before/tf2_demo_native.exe | 7848ff717cf80c785b4af0d5108ac490a5dbade5e5eeb62f2cf06a6b029d3ddc | t117-merge 脏树（HEAD 18c9ec67 + A1d-1 在途）+ bsp_map.cpp = **106945cc** |
| after (B) | .scratch/ab/exe-after/tf2_demo_native.exe | af9362925355ad37b23a2af10e9e6096468d670db4445671aee5d061e2517762 | 同一脏树 + bsp_map.cpp = **197ec7f2** |
| 干净对照（非本 A/B） | .scratch/ab/branch-before.exe / .scratch/ab/branch-after.exe | 89b07c75… / be385113…（完整 sha 见 .scratch/ab/branch-pair.log） | t108-materials **干净树**构建，对应 d5d764d8 / ec492f82；overlayMatch= 0、3,743,744 B。说明两臂不是干净构建，但其差异仍只来自 bsp_map.cpp |

git 事实：\`git diff 106945cc 197ec7f2\` 只有 native/src/bsp_map.cpp +8/-4（SURF_* 常量改名）；\`git diff 197ec7f2 HEAD -- native/\` 为空。两臂差异与 A1d-1 在途改动无关。

## 帧
tick 0；分辨率 1264x681；BMP 各 2,582,406 字节；四帧 sha256 全部
\`b94fa3a4fceadf06f17d038bb20fb1b4a1308697e92399e229404345213d0215\`
- frame-a1.bmp / frame-a2.bmp / frame-b1.bmp / frame-b2.bmp
- cmp：a1 vs a2 IDENTICAL（同 exe 确定性）；b1 vs b2 IDENTICAL；**a1 vs b1 IDENTICAL（A/B 本体）**
- PNG 与 diff：evidence/E/ab/ab-2012/png/（frame-*.png；diff-a1-a2.png / diff-b1-b2.png / diff-a1-b1.png 的 ImageChops getbbox 全 None，extrema 全 0）

## trace（a1/a2/b1/b2 完全相同，各 3 行）
\`\`\`
gpu: world lightmap status=active intensity=0.427 atlas=1 bump=0 env=0 vertices=727083 lightmapped=726849 bounds=(-0.90,-0.84,0.10)..(0.90,0.84,1.40) lightmapEnabled=1
gpu: world vis cameraCluster=2108 visibleFromCamera=858 clusters=2940 clusteredTriangles=34517 hiddenTriangles=25995 withoutCluster=207844 inputTriangles=242361 drawnTriangles=216366 clipApplied=1 state=active eyeMap=(1359.6,-538.8,73.9) reason=hid 25995 of 242361 triangles from cluster 2108 (609 kept by a cluster past the first)
gpu: world geometry displacedTriangles=199616 waterTriangles=36
\`\`\`

## 树 manifest
- 窗口 log 三值（run-window.sh:90,122,125 配方）：before/mid/after = c5e60fb52e5f6064c5def8480917c79db4c6aafd4a30199febb957007bd4538f / 3b7e386653334bd8168fb783c24248bd365e9a4ab5824fe9f4e5bcf9c7cd77ad / c5e60fb5…（mid 是在 bsp_map.cpp 临时换版期间采样，设计如此）。
- 补拍后重算 = 44fbb0a3a2cf29ad25f3966a9b58dd7736093f0334c15a7f8ea94f482ca92a3a；差异原因：native/ 脏集合变化（trace 三文件已提交为 db2f85b7），与补拍无关（补拍只跑 exe，未改树，bsp_map.cpp 保持干净）。

## 锁
20:12:01 本窗口 mkdir 取锁（空目录、无 owner），129s 后 trap rmdir 释放；20:14:13 A 的新跑（t117-merge pid=58324）重新占锁。全程只等不删。
备注：cap-2012.done 未生成（脚本在 touch 前退出），但帧/cmp/trace 产物齐全。
