// Pre-fix text of dynamicBrushRotationRows, extracted verbatim from
// native/src/main.cpp at commit a58756ff (the base this branch was cut from).
// Kept so the lock-free check can be re-run against the DEFECTIVE code at any
// time: dynamic-brush-rotation-check.sh --source <this file> --out <dir>
// reproduces the RED reading without reverting the fix.
void dynamicBrushRotationRows(const float angles[3], float rows[12]) {
  constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
  const float sp = std::sin(angles[0] * kDegToRad), cp = std::cos(angles[0] * kDegToRad);
  const float sy = std::sin(angles[1] * kDegToRad), cy = std::cos(angles[1] * kDegToRad);
  const float sr = std::sin(angles[2] * kDegToRad), cr = std::cos(angles[2] * kDegToRad);
  const float m00 = cp * cy, m01 = sr * sp * cy + cr * -sy, m02 = cr * sp * cy + sr * sy;
  const float m10 = cp * sy, m11 = sr * sp * sy + cr * cy, m12 = cr * sp * sy + -sr * cy;
  const float m20 = -sp, m21 = sr * cp, m22 = cr * cp;
  rows[0] = m00; rows[1] = m02; rows[2] = m01;
  rows[4] = m10; rows[5] = m12; rows[6] = m11;
  rows[8] = m20; rows[9] = m22; rows[10] = m21;
}
