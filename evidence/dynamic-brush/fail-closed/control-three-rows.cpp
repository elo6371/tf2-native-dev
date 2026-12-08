// Fail-closed control 2: the function exists but only three of the nine rotation
// assignments survive -- the splice would score a half-written block.
void dynamicBrushRotationRows(const float angles[3], float rows[12]) {
  rows[0] = m00; rows[1] = m01; rows[2] = m02;
}