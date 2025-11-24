void multiple_dead_stores() {
  int x;
  x = 1; // Dead
  x = 2; // Dead
  x = 3; // Live
}
