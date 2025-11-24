// test/dse_simple.c
void simple_dead_store() {
  int x;
  x = 10; // Dead - immediately overwritten
  x = 20; // Live
}
