void conditional_store(int cond) {
  int x;
  x = 10; // May be live if cond is true
  if (cond) {
    return;
  }
  x = 20; // Live
}
