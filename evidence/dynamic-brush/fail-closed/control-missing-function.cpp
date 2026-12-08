// Fail-closed control 1: the product function is absent (renamed, moved or deleted).
void somethingElse(const float angles[3], float rows[12]) {
  rows[0] = angles[0];
}