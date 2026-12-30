// Extracted from main_frame_entities.h (architecture modularization)
        if (tf2::native::main_internal::g_cliCosmetics && sceneTickResolved) {
          tf2::native::WearableTableRequest cosmeticRequest;
          cosmeticRequest.tick = resolvedSceneTick;
          cosmeticRequest.schema = itemSchema.get();
          cosmeticRequest.assetRootValid = assets.valid();
          cosmeticRequest.schemaError = itemSchemaStatus;
          cosmeticRequest.allowOwnerGenerationChange =
            (g_recordingClassification.kind == tf2::native::DemoRecordingKind::Pov);
          cosmeticRequest.includeHalloween = tf2::native::main_internal::g_cliHalloweenCosmetics;
          const double cosLookStartMs = g_perfScene.active ? tf2::native::main_internal::traceNowMs() : 0.0;
          static constexpr std::uint64_t kUnsetCosmGen = (std::numeric_limits<std::uint64_t>::max)();
          static std::int32_t cachedCosmeticTick = -2;
          static std::uint64_t cachedCosmeticSessionGen = kUnsetCosmGen;
          static bool cachedCosmeticAllowGen = false;
          static bool cachedCosmeticHalloween = true;
          static const void* cachedCosmeticSchema = nullptr;
          static bool cachedCosmeticRootValid = false;
          static tf2::native::WearableInstanceTable cachedCosmeticTable;
          static std::array<std::uint8_t, 2048> cachedWearableSlots{};
          static std::array<std::int32_t, 34> cachedPlayerClassIds{};
          static std::array<std::int64_t, 34> cachedPlayerTfClasses{};
          // Sentinel must not be 0 because g_demoSessionGeneration starts at 0.
          static std::uint64_t cachedWearableClassMaskGen = kUnsetCosmGen;
          static std::size_t cachedWearableSchemaSize = 0;
          static std::vector<std::uint8_t> cachedIsWearableClassId;
          if (cachedWearableClassMaskGen != g_demoSessionGeneration
              || cachedWearableSchemaSize != demoNetworkSummary.serverClassSchemas.size()) {
            cachedWearableClassMaskGen = g_demoSessionGeneration;
            cachedWearableSchemaSize = demoNetworkSummary.serverClassSchemas.size();
            std::size_t maxCls = cachedWearableSchemaSize;
            for (const auto& sc : demoNetworkSummary.serverClassSchemas) {
              if (sc.id >= 0 && static_cast<std::size_t>(sc.id) + 1u > maxCls) {
                maxCls = static_cast<std::size_t>(sc.id) + 1u;
              }
            }
            cachedIsWearableClassId.assign(maxCls, 0u);
            for (const auto& sc : demoNetworkSummary.serverClassSchemas) {
              if (sc.id >= 0 && static_cast<std::size_t>(sc.id) < cachedIsWearableClassId.size()
                  && !sc.name.empty() && sc.name.find("Wearable") != std::string::npos) {
                cachedIsWearableClassId[static_cast<std::size_t>(sc.id)] = 1u;
              }
            }
            cachedCosmeticTick = -2;
            cachedWearableSlots.fill(0u);
            cachedPlayerClassIds.fill(-1);
            cachedPlayerTfClasses.fill(-1);
          }
          bool cosmeticCanReuseIncremental = false;
          if (cachedCosmeticSessionGen == g_demoSessionGeneration
              && cachedCosmeticTick >= 0
              && cachedCosmeticAllowGen == cosmeticRequest.allowOwnerGenerationChange
              && cachedCosmeticHalloween == cosmeticRequest.includeHalloween
              && cachedCosmeticSchema == static_cast<const void*>(cosmeticRequest.schema)
              && cachedCosmeticRootValid == cosmeticRequest.assetRootValid
              && replayChanges.incremental
              && resolvedSceneTick >= cachedCosmeticTick) {
            cosmeticCanReuseIncremental = true;
            for (std::size_t s = 0; s < replayChanges.slots.size(); ++s) {
              if (replayChanges.slots[s] == 0u) continue;
              if (s < cachedWearableSlots.size() && cachedWearableSlots[s] != 0u) {
                cosmeticCanReuseIncremental = false;
                break;
              }
              if (s >= currentEntityStates.size()) continue;
              const std::int32_t cid = currentEntityStates[s].classId;
              const bool isWearCls = cid >= 0 && static_cast<std::size_t>(cid) < cachedIsWearableClassId.size()
                  && cachedIsWearableClassId[static_cast<std::size_t>(cid)] != 0u;
              if (isWearCls) {
                cosmeticCanReuseIncremental = false;
                break;
              }
              if (s > 0 && s <= 33) {
                const auto& pf = entityFieldCache.fields(s);
                const std::int64_t tfCls = pf.hasClass
                  ? (pf.playerClass.type == tf2::native::SendPropType::Float
                      ? static_cast<std::int64_t>(pf.playerClass.x) : pf.playerClass.intValue)
                  : -1;
                if (cid != cachedPlayerClassIds[s] || tfCls != cachedPlayerTfClasses[s]) {
                  cosmeticCanReuseIncremental = false;
                  break;
                }
              }
            }
            if (cosmeticCanReuseIncremental && demoNetworkSummary.wearableSlotCapture != nullptr) {
              const auto* cap = demoNetworkSummary.wearableSlotCapture;
              for (const auto& row : cachedCosmeticTable.rows) {
                bool known = false;
                if (row.entityIndex >= 0
                    && cap->generationAt(resolvedSceneTick, static_cast<std::uint32_t>(row.entityIndex), &known) != row.generation) {
                  cosmeticCanReuseIncremental = false;
                  break;
                }
                if (row.attribution.ownerIndex >= 0
                    && cap->generationAt(resolvedSceneTick, static_cast<std::uint32_t>(row.attribution.ownerIndex), &known) != row.attribution.ownerGeneration) {
                  cosmeticCanReuseIncremental = false;
                  break;
                }
              }
            }
          }
          if (cosmeticCanReuseIncremental) {
            cachedCosmeticTable.counters.tick = cosmeticRequest.tick;
            cachedCosmeticTable.counters.resolvedTick = resolvedSceneTick;
            cachedCosmeticTable.counters.stale = cosmeticRequest.tick - resolvedSceneTick;
            cachedCosmeticTick = resolvedSceneTick;
          } else if (cachedCosmeticSessionGen != g_demoSessionGeneration
              || cachedCosmeticTick != resolvedSceneTick
              || cachedCosmeticAllowGen != cosmeticRequest.allowOwnerGenerationChange
              || cachedCosmeticHalloween != cosmeticRequest.includeHalloween
              || cachedCosmeticSchema != static_cast<const void*>(cosmeticRequest.schema)
              || cachedCosmeticRootValid != cosmeticRequest.assetRootValid) {
            cachedCosmeticTable = tf2::native::buildWearableInstanceTableFromStates(
              demoNetworkSummary, cosmeticRequest, currentEntityStates, resolvedSceneTick, true);
            cachedCosmeticSessionGen = g_demoSessionGeneration;
            cachedCosmeticTick = resolvedSceneTick;
            cachedCosmeticAllowGen = cosmeticRequest.allowOwnerGenerationChange;
            cachedCosmeticHalloween = cosmeticRequest.includeHalloween;
            cachedCosmeticSchema = static_cast<const void*>(cosmeticRequest.schema);
            cachedCosmeticRootValid = cosmeticRequest.assetRootValid;
            cachedWearableSlots.fill(0u);
            for (const auto& row : cachedCosmeticTable.rows) {
              if (row.entityIndex >= 0 && static_cast<std::size_t>(row.entityIndex) < cachedWearableSlots.size()) {
                cachedWearableSlots[static_cast<std::size_t>(row.entityIndex)] = 1u;
              }
            }
            for (std::size_t s = 1; s <= 33 && s < currentEntityStates.size(); ++s) {
              cachedPlayerClassIds[s] = currentEntityStates[s].classId;
              const auto& pf = entityFieldCache.fields(s);
              cachedPlayerTfClasses[s] = pf.hasClass
                ? (pf.playerClass.type == tf2::native::SendPropType::Float
                    ? static_cast<std::int64_t>(pf.playerClass.x) : pf.playerClass.intValue)
                : -1;
            }
          }
          const tf2::native::WearableInstanceTable& cosmeticTable = cachedCosmeticTable;
          if (g_perfScene.active) {
            g_perfScene.attachLookupMs += tf2::native::main_internal::traceNowMs() - cosLookStartMs;
          }
          cosmeticExamined = cosmeticTable.counters.examined;
          cosmeticRenderable = cosmeticTable.counters.renderable;
          cosmeticWorldRenderable = cosmeticTable.counters.drawPathWorld;
          auto& drawnBodyEntities = scratchDrawnBodyEntities;
          drawnBodyEntities.clear();
          for (const auto& body : drawCandidates) {
            if (!body.transform.hasOrigin || body.viewModelSkipped) continue;
            const bool bodyIsPlayer = body.className.find("Player") != std::string::npos
              || body.className.find("TFPlayer") != std::string::npos
              || body.playerClassFallback;
            if (bodyIsPlayer) {
              const std::int32_t bodyEnt = static_cast<std::int32_t>(body.entityIndex);
              drawnBodyEntities.insert(bodyEnt);
              if (attachOwnerVisibility.find(bodyEnt) == attachOwnerVisibility.end()) {
                attachOwnerVisibility[bodyEnt] = classifyAttachOrigin(bodyEnt, body.transform.origin);
              }
            }
          }
          auto& rankedCosmetics = scratchRankedCosmetics;
          rankedCosmetics.clear();
          for (std::size_t rowIdx = 0; rowIdx < cosmeticTable.rows.size(); ++rowIdx) {
            const auto& row = cosmeticTable.rows[rowIdx];
            if (!row.renderable || row.path != tf2::native::WearableDrawPath::World) continue;
            const std::int32_t ownerIndex = row.attribution.ownerIndex;
            if (ownerIndex < 0 || drawnBodyEntities.count(ownerIndex) == 0) {
              ++cosmeticNoOwnerBody;
              continue;
            }
            if (hasPlaceholder(row.model.path)) {
              ++cosmeticTemplateRefused;
              continue;
            }
            const auto visIt = attachOwnerVisibility.find(ownerIndex);
            const auto vis = visIt != attachOwnerVisibility.end() ? visIt->second : std::pair<int, float>{2, 0.0f};
            rankedCosmetics.push_back({rowIdx, vis.first, vis.second, ownerIndex});
          }
          std::stable_sort(rankedCosmetics.begin(), rankedCosmetics.end(),
            [](const RankedCosmetic& lhs, const RankedCosmetic& rhs) {
              if (lhs.tier != rhs.tier) return lhs.tier < rhs.tier;
              if (lhs.distSq != rhs.distSq) return lhs.distSq < rhs.distSq;
              return lhs.ownerIndex < rhs.ownerIndex;
            });
          for (const auto& rankedRow : rankedCosmetics) {
            const auto& row = cosmeticTable.rows[rankedRow.rowIdx];
            const std::int32_t ownerIndex = rankedRow.ownerIndex;
            CosmeticDraw cosmetic;
            cosmetic.ownerEntityIndex = ownerIndex;
            cosmetic.wearableEntityIndex = row.entityIndex;
            cosmetic.modelPath = row.model.path;
            cosmetic.body = row.body;
            cosmetic.skin = row.skin;
            cosmetic.associatedWeaponEntityIndex = row.associatedWeaponEntityIndex;
            if (row.model.hasItemDefinitionIndex) {
              cosmeticItemsByOwner[ownerIndex].push_back(row.model.itemDefinitionIndex);
            }
            if (interactivePlayback) {
              std::string normalizedPath;
              bool deferred = false;
              const bool resolvedFast = tryResolveAttachMeshFast(
                cosmetic.modelPath, cosmeticMeshBooks, cosmeticMeshTried,
                cosmetic.cacheKey, normalizedPath, deferred, true);
              if (g_perfScene.active && !cosmetic.modelPath.empty()) ++g_perfScene.attachCalls;
              if (!resolvedFast && deferred) {
                if (!resolveAttachUrgentSync(
                      cosmetic.modelPath, normalizedPath, rankedRow.tier, true,
                      cosmeticMeshBooks, cosmeticMeshTried,
                      tf2::native::EntityMeshPriority::WorldProp, "cosmetic",
                      cosmetic.cacheKey)) {
                  pendingSceneAttach.push_back({
                    cosmetic.modelPath, std::move(normalizedPath),
                    tf2::native::EntityMeshPriority::WorldProp, "cosmetic", true,
                    ownerIndex, rankedRow.tier, rankedRow.distSq});
                }
              }
            } else {
              cosmetic.cacheKey = supplyAttachMesh(
                cosmetic.modelPath, cosmeticMeshBooks, cosmeticMeshTried,
                tf2::native::EntityMeshPriority::WorldProp, "cosmetic");
            }
            if (cosmetic.cacheKey.empty()) {
              ++cosmeticNoMesh;
              continue;
            }
            const auto familyCount = entitySkinFamilyCountByKey.find(cosmetic.cacheKey);
            if (familyCount != entitySkinFamilyCountByKey.end()) {
              cosmetic.familyCount = familyCount->second;
            }
            cosmeticOwnedEntities.insert(row.entityIndex);
            cosmeticsByOwner[ownerIndex].push_back(std::move(cosmetic));
          }
          for (const auto& entry : cosmeticsByOwner) {
            cosmeticDemand += entry.second.size();
          }
          // BUDGET, task-41. A cosmetic joins the PLAYER draw group -- it is part
          // of a body, not scenery -- but it may never take a slot from a body:
          // the bodies keep exactly the player budget they had before this feature
          // existed, and the pieces take what is left of the frame's draw budget
          // AFTER the held weapons have taken theirs. That is what the props give
          // up. So the populations lose in a fixed order -- bodies, then weapons,
          // then cosmetics, then props -- and a body is never dropped in favour of
          // a hat. A piece that finds no slot is counted in cosmeticOverBudget
          // rather than silently vanishing.
          cosmeticBudget = std::min(cosmeticDemand, propBudget);
          propBudget -= cosmeticBudget;
        }
