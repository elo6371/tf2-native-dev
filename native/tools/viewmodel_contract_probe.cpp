#include "asset_root.h"
#include "model_loader.h"
#include "viewmodel.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

namespace {

const char* resolutionName(tf2::native::ModelAssetResolution value) {
  using tf2::native::ModelAssetResolution;
  switch (value) {
    case ModelAssetResolution::FoundLoose: return "found-loose";
    case ModelAssetResolution::FoundVpk: return "found-vpk";
    case ModelAssetResolution::Missing: return "missing";
    case ModelAssetResolution::Ambiguous: return "ambiguous";
    default: return "unknown";
  }
}

const char* statusName(tf2::native::ViewModelStatus value) {
  return value == tf2::native::ViewModelStatus::Ok ? "ok" : "failed";
}

const char* handName(tf2::native::ViewModelHand value) {
  return value == tf2::native::ViewModelHand::Left ? "left" : "right";
}

std::string jsonEscape(const std::string& value) {
  std::string out;
  out.reserve(value.size() + 8);
  for (const char character : value) {
    switch (character) {
      case '\\': out += "\\\\"; break;
      case '"': out += "\\\""; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (static_cast<unsigned char>(character) < 32) out += '?';
        else out += character;
    }
  }
  return out;
}

// A1b reading: which way is "up" in the file this model's vertices live in?
//
// The ViewModel pass applies no axis permutation: model space goes through the
// hand matrix and the placement translation unchanged. So whether the arms are
// Y-up (like the player models entity_model.cpp permutes out of VVD space) or
// already Source Z-up (like map props) has to be read off the asset, not
// assumed. This prints the evidence the answer rests on, and nothing else:
// the draw mesh's own vertex bounds (what the GPU receives), the bind-pose
// translation of every bone (poseToBone column 3, the matrix the skinning path
// consumes), and each bone's raw rest position (mstudiobone_t::pos).
//
// It is a dump, not a verdict: a weapon model's longest axis is its barrel, so
// "tallest axis" alone cannot tell up from forward. The verdict comes from
// comparing like bones across models -- c_<class>_arms.mdl against
// models/player/<class>.mdl, whose VVD space entity_model.cpp already pins.
void dumpSpace(const tf2::native::ViewModelRequest& request) {
  const char* axisNames[3] = {"X", "Y", "Z"};
  if (request.mesh.vertices.empty()) {
    std::cout << "meshspace vertices=0\n";
  } else {
    std::array<float, 3> minimum = request.mesh.vertices.front().position;
    std::array<float, 3> maximum = minimum;
    for (const auto& vertex : request.mesh.vertices) {
      for (int axis = 0; axis < 3; ++axis) {
        if (vertex.position[axis] < minimum[axis]) minimum[axis] = vertex.position[axis];
        if (vertex.position[axis] > maximum[axis]) maximum[axis] = vertex.position[axis];
      }
    }
    std::array<float, 3> span{};
    int tallest = 0;
    for (int axis = 0; axis < 3; ++axis) {
      span[axis] = maximum[axis] - minimum[axis];
      if (span[axis] > span[tallest]) tallest = axis;
    }
    std::cout << "meshspace vertices=" << request.mesh.vertices.size()
      << " min=" << minimum[0] << "," << minimum[1] << "," << minimum[2]
      << " max=" << maximum[0] << "," << maximum[1] << "," << maximum[2]
      << " span=" << span[0] << "," << span[1] << "," << span[2]
      << " spanTallestAxis=" << axisNames[tallest] << "\n";
  }

  std::size_t poseValid = 0;
  std::array<float, 3> poseMin{};
  std::array<float, 3> poseMax{};
  std::array<float, 3> restMin{};
  std::array<float, 3> restMax{};
  bool haveBounds = false;
  for (const auto& bone : request.bones) {
    if (bone.poseToBoneValid) ++poseValid;
    const float pose[3] = {bone.poseToBone[3], bone.poseToBone[7], bone.poseToBone[11]};
    if (!haveBounds) {
      for (int axis = 0; axis < 3; ++axis) {
        poseMin[axis] = poseMax[axis] = pose[axis];
        restMin[axis] = restMax[axis] = bone.position[axis];
      }
      haveBounds = true;
      continue;
    }
    for (int axis = 0; axis < 3; ++axis) {
      if (pose[axis] < poseMin[axis]) poseMin[axis] = pose[axis];
      if (pose[axis] > poseMax[axis]) poseMax[axis] = pose[axis];
      if (bone.position[axis] < restMin[axis]) restMin[axis] = bone.position[axis];
      if (bone.position[axis] > restMax[axis]) restMax[axis] = bone.position[axis];
    }
  }
  if (haveBounds) {
    std::cout << "bindspace bones=" << request.bones.size()
      << " poseToBoneValid=" << poseValid
      << " poseMin=" << poseMin[0] << "," << poseMin[1] << "," << poseMin[2]
      << " poseMax=" << poseMax[0] << "," << poseMax[1] << "," << poseMax[2]
      << " restMin=" << restMin[0] << "," << restMin[1] << "," << restMin[2]
      << " restMax=" << restMax[0] << "," << restMax[1] << "," << restMax[2] << "\n";
  }
  // Where each bone's BIND frame sits in model space -- the space the vertices
  // are in. poseToBone maps model space into bone space (it is the inverse
  // bind: animation_binding.cpp composes skin = boneModel * poseToBone and
  // builds boneModel from inverse(poseToBone)), so a bone's model-space bind
  // origin is the translation of that inverse. Reading the raw poseToBone
  // column instead puts a hand under the floor.
  std::array<float, 3> bindMin{};
  std::array<float, 3> bindMax{};
  bool haveBind = false;
  for (const auto& bone : request.bones) {
    if (!bone.poseToBoneValid) continue;
    const auto& matrix = bone.poseToBone;
    const float translation[3] = {matrix[3], matrix[7], matrix[11]};
    float bind[3] = {0.0f, 0.0f, 0.0f};
    for (int row = 0; row < 3; ++row) {
      bind[row] = -(matrix[row] * translation[0] + matrix[4 + row] * translation[1]
        + matrix[8 + row] * translation[2]);
    }
    if (!haveBind) {
      for (int axis = 0; axis < 3; ++axis) bindMin[axis] = bindMax[axis] = bind[axis];
      haveBind = true;
      continue;
    }
    for (int axis = 0; axis < 3; ++axis) {
      if (bind[axis] < bindMin[axis]) bindMin[axis] = bind[axis];
      if (bind[axis] > bindMax[axis]) bindMax[axis] = bind[axis];
    }
  }
  if (haveBind) {
    std::cout << "bindpos bones=" << request.bones.size()
      << " min=" << bindMin[0] << "," << bindMin[1] << "," << bindMin[2]
      << " max=" << bindMax[0] << "," << bindMax[1] << "," << bindMax[2] << "\n";
  }
  // Every bone, in file order. The interesting rows are the ones a reader can
  // hold against another model's skeleton; printing the whole table keeps the
  // probe from deciding which bones matter.
  for (std::size_t index = 0; index < request.bones.size(); ++index) {
    const auto& bone = request.bones[index];
    std::cout << "bone index=" << index
      << " name=\"" << jsonEscape(bone.name) << "\""
      << " parent=" << bone.parent
      << " poseValid=" << (bone.poseToBoneValid ? 1 : 0)
      << " rest=" << bone.position[0] << "," << bone.position[1] << "," << bone.position[2]
      << " pose=" << bone.poseToBone[3] << "," << bone.poseToBone[7] << "," << bone.poseToBone[11]
      << " bind=" << -(bone.poseToBone[0] * bone.poseToBone[3]
        + bone.poseToBone[4] * bone.poseToBone[7] + bone.poseToBone[8] * bone.poseToBone[11])
      << "," << -(bone.poseToBone[1] * bone.poseToBone[3]
        + bone.poseToBone[5] * bone.poseToBone[7] + bone.poseToBone[9] * bone.poseToBone[11])
      << "," << -(bone.poseToBone[2] * bone.poseToBone[3]
        + bone.poseToBone[6] * bone.poseToBone[7] + bone.poseToBone[10] * bone.poseToBone[11])
      << "\n";
  }
}

void usage() {
  std::cerr << "usage: viewmodel_contract_probe --tf-root <tf> --model <v_*.mdl>"
               " [--hand right|left] [--fov <n>] [--dump-attachments] [--dump-space]"
               " [--entity-model]\n";
}

const char* attachmentStatusName(tf2::native::ViewModelAttachmentStatus value) {
  using tf2::native::ViewModelAttachmentStatus;
  switch (value) {
    case ViewModelAttachmentStatus::Valid: return "valid";
    case ViewModelAttachmentStatus::Partial: return "partial";
    default: return "invalid";
  }
}

} // namespace

int main(int argc, char** argv) {
  std::filesystem::path tfRoot;
  std::string model;
  std::string hand = "right";
  bool fovGiven = false;
  double fovValue = 0.0;
  bool dumpAttachments = false;
  bool dumpSpaceWanted = false;
  bool entityModel = false;
  for (int index = 1; index < argc; ++index) {
    const std::string argument = argv[index];
    if (argument == "--tf-root" && index + 1 < argc) {
      tfRoot = std::filesystem::u8path(argv[++index]);
    } else if (argument == "--model" && index + 1 < argc) {
      model = argv[++index];
    } else if (argument == "--hand" && index + 1 < argc) {
      hand = argv[++index];
    } else if (argument == "--fov" && index + 1 < argc) {
      fovGiven = true;
      fovValue = std::atof(argv[++index]);
    } else if (argument == "--dump-attachments") {
      dumpAttachments = true;
    } else if (argument == "--dump-space") {
      dumpSpaceWanted = true;
    } else if (argument == "--entity-model") {
      entityModel = true;
    } else {
      usage();
      return 2;
    }
  }
  if (tfRoot.empty() || model.empty() || (hand != "right" && hand != "left")) {
    usage();
    return 2;
  }

  const auto root = tf2::native::AssetRoot::fromPath(tfRoot);
  const auto handValue = hand == "left" ? tf2::native::ViewModelHand::Left
                                        : tf2::native::ViewModelHand::Right;
  std::optional<float> fov;
  if (fovGiven) fov = static_cast<float>(fovValue);

  // The probe goes through the same builder the product uses. A probe that
  // re-implemented the request would prove nothing about the product path.
  // --entity-model picks the builder the product uses for the model a ViewModel
  // ENTITY names, which is the c_<class>_arms.mdl the arms question is about;
  // it differs from the --viewmodel builder only by not requiring the v_ prefix.
  const auto request = entityModel
    ? tf2::native::buildViewModelCompanionRequest(root, model, handValue, fov)
    : tf2::native::buildViewModelRequest(root, model, handValue, fov);

  const auto right = tf2::native::viewModelHandMatrix(tf2::native::ViewModelHand::Right);
  const auto left = tf2::native::viewModelHandMatrix(tf2::native::ViewModelHand::Left);
  const bool handProbePassed = right[0] == 1.0f && left[0] == -1.0f
    && right[5] == 1.0f && left[5] == 1.0f
    && right[10] == 1.0f && left[10] == 1.0f;
  // The mirror must be the only difference: Y and Z are untouched in both.
  const bool mirrorOnlyX = right[5] == left[5] && right[10] == left[10]
    && right[0] == -left[0];

  const bool resourceComplete = request.resources.mdlReadable && request.resources.vvdPresent
    && request.resources.vtxPresent;
  const bool fovClamped = fovGiven
    && std::fabs(request.fov - static_cast<float>(fovValue)) > 1e-4f;
  const bool attachmentsAllValid = request.attachmentCount != 0
    && request.attachments.size() == request.attachmentCount
    && request.attachmentsInvalid == 0 && request.attachmentsPartial == 0;
  // "Failed or stably fell back": the request is still usable, and the damaged
  // attachment was recorded rather than silently used.
  const bool fallbackStable = request.status == tf2::native::ViewModelStatus::Ok
    && (request.attachmentsInvalid == 0 || !request.attachmentReason.empty());
  // Is the *chosen* placement attachment's local matrix the identity? On
  // `v_scattergun_scout` it is, and that is a reading rather than a curiosity:
  // when A is the identity, no frame can separate "the attachment stage was
  // applied" from "it was skipped", so the chain's only witnesses are H (the
  // left-hand mirror) and T (the FOV and the placement translation). Asserting it
  // makes that limit explicit, and turns red if the asset ever changes enough to
  // give the A stage a witness of its own.
  bool alignmentIsIdentity = false;
  if (request.alignmentIndex >= 0
      && static_cast<std::size_t>(request.alignmentIndex) < request.attachments.size()) {
    const auto& chosen = request.attachments[static_cast<std::size_t>(request.alignmentIndex)];
    const float expected[3][3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    const float* basis[3] = {chosen.axisX.data(), chosen.axisY.data(), chosen.axisZ.data()};
    alignmentIsIdentity = true;
    for (int column = 0; column < 3; ++column) {
      for (int row = 0; row < 3; ++row) {
        if (std::fabs(basis[column][row] - expected[column][row]) > 1e-5f) alignmentIsIdentity = false;
      }
      if (std::fabs(chosen.origin[column]) > 1e-5f) alignmentIsIdentity = false;
    }
  }
  const bool contractOk = request.status == tf2::native::ViewModelStatus::Ok
    && resourceComplete && request.resources.meshReady && attachmentsAllValid
    && handProbePassed && request.alignmentIndex >= 0;

  std::cout << "{\"model\":\"" << jsonEscape(request.path) << "\""
    << ",\"resolution\":\"" << resolutionName(request.resolution) << "\""
    << ",\"status\":\"" << statusName(request.status) << "\""
    << ",\"reason\":\"" << jsonEscape(request.reason) << "\""
    << ",\"mdlReadable\":" << (request.resources.mdlReadable ? "true" : "false")
    << ",\"vvdPresent\":" << (request.resources.vvdPresent ? "true" : "false")
    << ",\"vtxPresent\":" << (request.resources.vtxPresent ? "true" : "false")
    << ",\"vtxVariant\":\"" << jsonEscape(request.resources.vtxVariant) << "\""
    << ",\"resourceComplete\":" << (resourceComplete ? "true" : "false")
    << ",\"companionsComplete\":" << (request.resources.companionsComplete ? "true" : "false")
    << ",\"meshReady\":" << (request.resources.meshReady ? "true" : "false")
    << ",\"meshReason\":\"" << jsonEscape(request.resources.meshReason) << "\""
    << ",\"meshVertices\":" << request.mesh.vertices.size()
    << ",\"meshIndices\":" << request.mesh.indices.size()
    << ",\"meshTriangleList\":" << (request.mesh.triangleList ? "true" : "false")
    << ",\"materialCount\":" << request.resources.materialCount
    << ",\"materialResolved\":" << request.resources.materialResolved
    << ",\"flatColorFallback\":" << (request.resources.flatColorFallback ? "true" : "false")
    << ",\"attachments\":" << request.attachments.size()
    << ",\"declaredAttachments\":" << request.attachmentCount
    << ",\"validAttachments\":" << request.attachmentsValid
    << ",\"partialAttachments\":" << request.attachmentsPartial
    << ",\"invalidAttachments\":" << request.attachmentsInvalid
    << ",\"attachmentStatus\":\"" << jsonEscape(request.attachmentReason) << "\""
    << ",\"alignmentName\":\"" << jsonEscape(request.alignmentName) << "\""
    << ",\"alignmentIndex\":" << request.alignmentIndex
    << ",\"alignmentReason\":\"" << jsonEscape(request.alignmentReason) << "\""
    << ",\"sequenceCount\":" << request.sequenceLabels.size()
    << ",\"bones\":" << request.bones.size()
    << ",\"defaultFov\":" << tf2::native::kDefaultViewModelFov
    << ",\"fov\":" << request.fov
    << ",\"fovGiven\":" << (fovGiven ? "true" : "false")
    << ",\"fovClamped\":" << (fovClamped ? "true" : "false")
    << ",\"fovLow\":" << tf2::native::normalizeViewModelFov(0.0f)
    << ",\"fovHigh\":" << tf2::native::normalizeViewModelFov(180.0f)
    << ",\"legacyFovDefault\":" << tf2::native::kLegacyViewModelFovDefaultInt
    << ",\"migratedLegacyFov\":" << tf2::native::migrateLegacyViewModelFov(
        tf2::native::kLegacyViewModelFovDefaultInt)
    << ",\"chosenFovKept\":" << tf2::native::migrateLegacyViewModelFov(101)
    << ",\"hand\":\"" << handName(request.hand) << "\""
    << ",\"rightHandX\":" << right[0]
    << ",\"leftHandX\":" << left[0]
    << ",\"handProbePassed\":" << (handProbePassed ? "true" : "false")
    << ",\"mirrorOnlyX\":" << (mirrorOnlyX ? "true" : "false")
    << ",\"fallbackStable\":" << (fallbackStable ? "true" : "false")
    << ",\"alignmentIsIdentity\":" << (alignmentIsIdentity ? "true" : "false")
    << ",\"drawPass\":\"app\""
    << ",\"contractOk\":" << (contractOk ? "true" : "false") << "}\n";
  if (dumpAttachments) {
    // The attachment *contents* were never validated before: model_loader.cpp's
    // only consumer was a count check (`attachments.size() == attachmentCount`),
    // which a table of zeroes passes. This dump is what turned "every real
    // attachment is invalid" into a reading instead of a guess.
    for (const auto& attachment : request.attachments) {
      std::cout << "attachment name=\"" << jsonEscape(attachment.name) << "\""
        << " bone=" << attachment.bone
        << " status=" << attachmentStatusName(attachment.status)
        << " reason=\"" << jsonEscape(attachment.reason) << "\""
        << " origin=" << attachment.origin[0] << "," << attachment.origin[1] << "," << attachment.origin[2]
        << " axisX=" << attachment.axisX[0] << "," << attachment.axisX[1] << "," << attachment.axisX[2]
        << " axisY=" << attachment.axisY[0] << "," << attachment.axisY[1] << "," << attachment.axisY[2]
        << " axisZ=" << attachment.axisZ[0] << "," << attachment.axisZ[1] << "," << attachment.axisZ[2]
        << "\n";
    }
  }
  if (dumpSpaceWanted) dumpSpace(request);

  return contractOk ? 0 : 1;
}
