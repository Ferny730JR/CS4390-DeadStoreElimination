void dead_store_with_load() {
  int x, y;
  x = 10; // Live - read before next write
  y = x;  // Load from x
  x = 20; // Live
}
