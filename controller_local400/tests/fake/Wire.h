#pragma once
struct FakeWire {
  unsigned beginCount = 0;
  void *getHandle() { return nullptr; }
  void setSDA(unsigned) {}
  void setSCL(unsigned) {}
  void begin() { ++beginCount; }
};
static FakeWire Wire;
