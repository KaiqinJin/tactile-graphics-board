// Compile the production main.cpp against deterministic GPIO/I2C/UART doubles.
// This validates adapter logic; it is NOT a hardware-in-the-loop measurement.
#include "../src/main.cpp"
#include <new>
static int count = 0;
#define CHECK(x)                                                               \
  do {                                                                         \
    ++count;                                                                   \
    if (!(x)) {                                                                \
      std::printf("FAIL board:%d %s\n", __LINE__, #x);                         \
      std::exit(1);                                                            \
    }                                                                          \
  } while (0)
static void fixture(bool sdaHigh = true, bool sclHigh = true,
                    unsigned missingModules = 0) {
  fakeHook() = nullptr;
  fakeIrq() = 0;
  fakeTime() = 10000;
  fakeWrites() = 0;
  fakeMissingModules() = missingModules;
  Wire.beginCount = 0;
  permitRequested = false;
  memset(fakePins(), 0, 64 * sizeof(int));
  memset(fakeRegs(), 0, 24);
  fakePins()[PC2] = HIGH;
  fakePins()[PB9] = sdaHigh;
  fakePins()[PB8] = sclHigh;
  Serial.text.clear();
  Serial.rx.clear();
  hostSerial.text.clear();
  hostSerial.rx.clear();
  controller.~Controller();
  new (&controller) Controller(board);
  owner = LinkOwner();
  parsers[0] = Parser();
  parsers[1] = Parser();
  board.modules.invalidate();
  setup();
  CHECK(!controller.armed && !permitRequested && digitalRead(PC6) == LOW);
  CHECK(board.modules.ready() == (sdaHigh && sclHigh && !missingModules));
  command("CONFIRM LOCAL400", Serial, 0);
}
int main() {
  for (bool sdaHigh : {false, true}) {
    fixture(sdaHigh, !sdaHigh);
    CHECK(Wire.beginCount == 0 && fakeWrites() == 0);
    Serial.text.clear();
    Serial.feed("PING 12345\nI2C\n");
    loop();
    loop();
    CHECK(Serial.text.find("PONG 12345") != std::string::npos);
    CHECK(Serial.text.find(sdaHigh ? "I2C SDA=1 SCL=0" : "I2C SDA=0 SCL=1") !=
          std::string::npos);
    CHECK(Serial.text.find("A@45=SKIPPED B@46=SKIPPED C@47=SKIPPED") !=
          std::string::npos);
    CHECK(Wire.beginCount == 0 && fakeWrites() == 0);
    command("ARM", Serial, 0);
    CHECK(!controller.armed);
    fakePins()[PB8] = fakePins()[PB9] = HIGH;
    command("I2C", Serial, 0);
    CHECK(Wire.beginCount == 1 && fakeWrites() == 0);
    CHECK(Serial.text.find("A@45=OK B@46=OK C@47=OK") != std::string::npos);
    command("X", Serial, 0);
    CHECK(board.modules.ready() && !controller.armed);
  }

  fixture(true, true, 1u << 1);
  controller.emergency(Error::Bus);
  controller.poll(millis());
  Serial.text.clear();
  const int writesBeforeDiagnostics = fakeWrites();
  command("I2C", Serial, 0);
  CHECK(Serial.text.find("A@45=OK B@46=NO_REPLY C@47=OK") != std::string::npos);
  CHECK(fakeWrites() == writesBeforeDiagnostics);

  fixture();
  controller.confirmed = false;
  command("CONFIRM V16", Serial, 0);
  CHECK(!controller.confirmed);
  command("ARM", Serial, 0);
  CHECK(!controller.armed);
  command("CONFIRM LOCAL400", Serial, 0);
  CHECK(controller.confirmed);
  Serial.text.clear();
  command("S", Serial, 0);
  CHECK(Serial.text.find("profile=LOCAL400 active=20x20 q_min=-225 q_max=0") != std::string::npos);
  fixture();
  controller.frameReady = true;
  uint8_t outside[75] = {};
  outside[50] = 1;
  std::string invalidFrame("\xA5\x5A\x4B", 3);
  invalidFrame.append(reinterpret_cast<const char*>(outside), 75);
  invalidFrame.push_back(Parser::crc(outside, 75));
  Serial.feed(invalidFrame);
  servicePort(Serial, 0);
  CHECK(!controller.frameReady && !controller.armed);
  fixture();
  command("PING 4294967295", hostSerial, 1);
  CHECK(hostSerial.text.find("PONG 4294967295") != std::string::npos);
  hostSerial.text.clear();
  command("PING 4294967296", hostSerial, 1);
  CHECK(hostSerial.text.find("ERR PING") != std::string::npos &&
        !controller.armed);
  fixture();
  command("ARM", Serial, 0);
  CHECK(controller.armed);
  Serial.text.clear();
  command("I2C", Serial, 0);
  CHECK(Serial.text.find("ERR I2C DISARM FIRST") != std::string::npos);
  fakeTime() += 101;
  controller.heartbeat = millis();
  timerTick();
  command("C 0 50", Serial, 0);
  CHECK(controller.mask == 1);
  int writes = fakeWrites();
  command("X", Serial, 0);
  CHECK(fakeWrites() == writes && controller.state == State::CoilTest);
  CHECK(permitRequested && fakeRegs()[0][0] == 1);
  command("STOP", hostSerial, 1);
  CHECK(!permitRequested && !controller.armed);
  command("ARM", Serial, 0);
  CHECK(!controller.armed && controller.pending == Error::Stop);
  Serial.text.clear();
  command("CONFIRM LOCAL400", Serial, 0);
  CHECK(Serial.text.find("ERR CONFIRM STATE") != std::string::npos);
  controller.poll(millis());
  command("X", Serial, 0);
  CHECK(controller.idle() && controller.pending == Error::None);
  command("ARM", Serial, 0);
  fakeTime() += 101;
  command("C 0 50", Serial, 0);
  CHECK(!controller.mask); // cooling debt persists

  fixture();
  fakeHook() = []() { controller.emergency(Error::Estop); };
  command("ARM", Serial, 0);
  CHECK(!permitRequested && !controller.armed && digitalRead(PB1) == HIGH);
  CHECK(controller.pending == Error::Estop);

  fixture();
  controller.frameReady = true;
  command("LINK AUX", Serial, 0);
  CHECK(owner.active == 1 && !controller.frameReady && !controller.confirmed);
  command("CONFIRM LOCAL400", Serial, 0);
  CHECK(!controller.confirmed);
  command("CONFIRM LOCAL400", hostSerial, 1);
  CHECK(controller.confirmed);
  command("ARM", Serial, 0);
  CHECK(!controller.armed);
  command("ARM", hostSerial, 1);
  CHECK(controller.armed);
  controller.scan.step = true; // final STEP was high when READ arrived
  command("READ", hostSerial, 1);
  CHECK(!controller.armed && controller.idle());
  CHECK(controller.pending == Error::None && digitalRead(PC6) == LOW);
  command("ARM", hostSerial, 1);
  timerTick();
  CHECK(digitalRead(PA8) == LOW &&
        !controller.scan.step); // no stale pulse on re-arm

  fixture();
  Serial.feed(std::string("A\0RM\n", 5));
  servicePort(Serial, 0);
  CHECK(!controller.armed && Serial.text.find("ERR RX") != std::string::npos);
  controller.frameReady = true;
  std::string packet(79, '\0');
  packet[0] = '\xA5';
  packet[1] = '\x5A';
  packet[2] = 75;
  packet[78] = 1;
  Serial.feed(packet);
  servicePort(Serial, 0);
  CHECK(!controller.frameReady);
  command("W", Serial, 0);
  CHECK(controller.idle());

  fixture();
  command("ARM", Serial, 0);
  command("JOG S -0.2", Serial, 0);
  unsigned rising = 0;
  bool wasHigh = false;
  for (int tick = 0; tick < 10000; ++tick) {
    if (tick % 10 == 0)
      ++fakeTime();
    timerTick();
    bool high = digitalRead(PA8) == HIGH;
    if (high && !wasHigh)
      ++rising;
    if (high)
      CHECK(!wasHigh); // pulse cannot merge into next step
    wasHigh = high;
    if (tick % 10 == 0)
      loop();
  }
  CHECK(rising == 16 && controller.scan.position == -16 && controller.idle());
  CHECK(digitalRead(PB0) == HIGH); // configured positive LOW -> negative HIGH
  for (const char *bad : {"C 4294967296 50", "C 0 4294967297", "C -1 50",
                          "C 0 999999999999999999999", "JOG S nan",
                          "JOG S 1e100", "JOG S .2junk"}) {
    command(bad, Serial, 0);
    CHECK(controller.mask == 0 && controller.idle());
  }
  fakePins()[PC5] = HIGH;
  timerTick();
  CHECK(digitalRead(PC6) == LOW && digitalRead(PB1) == HIGH &&
        digitalRead(PA8) == LOW);
  std::printf("PASS %d production-adapter assertions; "
              "command/GPIO/UART/I2C/IRQ gate tests\n",
              count);
}
