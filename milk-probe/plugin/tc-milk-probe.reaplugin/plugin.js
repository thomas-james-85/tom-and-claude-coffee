function createPlugin(host) {
  const envService = "0000181a-0000-1000-8000-00805f9b34fb";
  const tempCharacteristic = "00002a6e-0000-1000-8000-00805f9b34fb";
  const batteryService = "0000180f-0000-1000-8000-00805f9b34fb";
  const batteryCharacteristic = "00002a19-0000-1000-8000-00805f9b34fb";
  const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const silenceMs = 3000;

  function bytesOf(data) {
    if (typeof data !== "string") return null;
    const clean = data.replace(/=+$/, "");
    const bytes = [];
    let buffer = 0;
    let bits = 0;
    for (const ch of clean) {
      const v = alphabet.indexOf(ch);
      if (v < 0) return null;
      buffer = (buffer << 6) | v;
      bits += 6;
      if (bits >= 8) {
        bits -= 8;
        bytes.push((buffer >> bits) & 0xff);
      }
    }
    return bytes;
  }

  function decodeTemperature(data) {
    const b = bytesOf(data);
    if (!b || b.length < 2) return null;
    let raw = b[0] | (b[1] << 8);
    if (raw & 0x8000) raw -= 0x10000;
    const c = raw / 100;
    return c > -20 && c < 150 ? c : null;
  }

  function decodeBattery(data) {
    const b = bytesOf(data);
    return b && b.length >= 1 && b[0] <= 100 ? b[0] : null;
  }

  return {
    id: "tc-milk-probe.reaplugin",
    onLoad() {
      return host.devices.bindDriver("milkprobe", {
        create() {
          let active;
          function stop(state) {
            if (!state || state.stopped) return;
            state.stopped = true;
            clearTimeout(state.timer);
          }
          return {
            vendor: "Tom & Claude",
            dataChannels: [
              {key: "milkTemperature", type: "number", unit: "°C"},
              {key: "battery", type: "number", unit: "%"}
            ],
            commands: [],
            async connect(session) {
              const state = {session, stopped: false, timer: null};
              active = state;
              let battery = 0;
              let ready;
              let failed;
              let settled = false;
              const firstReading = new Promise((resolve, reject) => {ready = resolve; failed = reject;});
              firstReading.catch(() => {});
              function succeed() { if (!settled) { settled = true; ready(); } }
              function fail(error) { if (!settled) { settled = true; failed(error); } }
              function watch() {
                clearTimeout(state.timer);
                state.timer = setTimeout(() => {
                  stop(state);
                  fail(new Error("Milk probe went quiet"));
                  session.reportDisconnected().catch(() => {});
                }, silenceMs);
              }
              try {
                const services = await session.gatt.discoverServices();
                if (!services.includes(envService)) throw new Error("Milk probe temperature service missing");
                session.gatt.onDisconnect(() => {
                  stop(state);
                  fail(new Error("Milk probe disconnected before its first reading"));
                });
                if (services.includes(batteryService)) {
                  try {
                    const b = decodeBattery(await session.gatt.read(batteryService, batteryCharacteristic));
                    if (b !== null) battery = b;
                  } catch (e) {}
                  try {
                    await session.gatt.subscribe(batteryService, batteryCharacteristic, (data) => {
                      const b = decodeBattery(data);
                      if (b !== null) battery = b;
                    });
                  } catch (e) {}
                }
                await session.gatt.subscribe(envService, tempCharacteristic, async (data, sample) => {
                  if (state.stopped) return;
                  const c = decodeTemperature(data);
                  if (c === null) return;
                  watch();
                  await session.publish({milkTemperature: c, battery}, sample);
                  if (!state.stopped) succeed();
                });
                if (!state.stopped && state.timer === null) watch();
                await firstReading;
              } catch (error) {
                stop(state);
                fail(error);
                throw error;
              }
            },
            disconnect() { stop(active); },
            async execute() { throw new Error("The milk probe has no commands"); }
          };
        }
      });
    }
  };
}
