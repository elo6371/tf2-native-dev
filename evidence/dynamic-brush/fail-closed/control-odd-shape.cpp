// Fail-closed control 3: nine assignments, but in a shape the gate has never seen
// (a rotation about the wrong axes). This is the "changed function shape" case: the
// assertion set must go red AND the state must not be labelled known-fixed or known-broken.
void dynamicBrushRotationRows(const float angles[3], float rows[12]) {
  constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
  const float sp = std::sin(angles[0]*kDegToRad), cp = std::cos(angles[0]*kDegToRad);
  const float sy = std::sin(angles[1]*kDegToRad), cy = std::cos(angles[1]*kDegToRad);
  const float sr = std::sin(angles[2]*kDegToRad), cr = std::cos(angles[2]*kDegToRad);
  const float m00 = cp*cy, m01 = sr*sp*cy + cr*-sy, m02 = cr*sp*cy + sr*sy;
  const float m10 = cp*sy, m11 = sr*sp*sy + cr*cy,  m12 = cr*sp*sy + -sr*cy;
  const float m20 = -sp,   m21 = sr*cp,            m22 = cr*cp;
  rows[0] = m02; rows[1] = m00; rows[2] = m01;
  rows[4] = m12; rows[5] = m10; rows[6] = m11;
  rows[8] = m22; rows[9] = m20; rows[10] = m21;
}