void array_dead_store() {
  int arr[10];
  arr[0] = 5;  // Dead - immediately overwritten
  arr[0] = 10; // Live
}
