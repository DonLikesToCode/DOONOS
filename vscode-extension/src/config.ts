// workspace build command settings
export const makeCommand = "make";
export const buildTarget = "build";
export const uploadTarget = "upload";

// workspace program slot settings
export const minimumProgramSlot = 1;
export const maximumProgramSlot = 8;
export const programSlots = Object.freeze(
  Array.from(
    { length: maximumProgramSlot - minimumProgramSlot + 1 },
    (_, index) => minimumProgramSlot + index,
  ),
);
export const selectedProgramSlotKey = "doonos.selectedSlot";
export const slotStatusPriority = 100;

// supported serial device patterns
export const candidatePortPrefix = "candidate (unverified): ";
export const candidatePortPatterns: Partial<Record<NodeJS.Platform, RegExp>> = {
  darwin: /^\/dev\/cu\.usbmodem/i,
  win32: /^COM\d+$/i,
  linux: /^\/dev\/ttyACM\d+$/i,
};

// live telemetry buffer limits
export const serialLineBufferLimit = 16_384;
export const liveSampleLimit = 300;
