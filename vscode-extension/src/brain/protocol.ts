const sampleFieldCount = 14;
export const gainNames = ["kP", "kI", "kD", "kF", "kS", "kV", "kA", "kG"] as const;
export const gainScale = 1_000_000;
const minimumMotorId = -32_768;
const maximumMotorId = 32_767;
const minimumSignedInteger = -2_147_483_648;
const maximumSignedInteger = 2_147_483_647;
const maximumUnsignedInteger = 4_294_967_295;

export function parseSampleLine(line: string): number[] | undefined {
  if (!line.startsWith("D1,S,")) {
    return undefined;
  }
  const fields = line.slice("D1,S,".length).split(",");
  const values = fields.map((field) => Number(field.trim()));
  if (
    fields.length !== sampleFieldCount ||
    fields.some((field) => !/^-?\d+$/.test(field.trim())) ||
    values.some((value) => !Number.isSafeInteger(value)) ||
    values[0] < minimumMotorId ||
    values[0] > maximumMotorId ||
    values[1] < 0 ||
    values[1] > maximumUnsignedInteger ||
    values[2] < 0 ||
    values[2] > maximumUnsignedInteger ||
    values.slice(3).some(
      (value) =>
        value < minimumSignedInteger || value > maximumSignedInteger,
    )
  ) {
    return undefined;
  }
  return values;
}

export function formatGainLine(
  motorIdValue: unknown,
  gains: unknown,
): string {
  const motorId =
    typeof motorIdValue === "number"
      ? motorIdValue
      : Number(String(motorIdValue ?? ""));
  if (
    motorIdValue === undefined ||
    String(motorIdValue).trim() === "" ||
    !Number.isSafeInteger(motorId) ||
    motorId < minimumMotorId ||
    motorId > maximumMotorId
  ) {
    throw new Error("Motor ID must be a bounded signed integer.");
  }
  if (
    !gains ||
    typeof gains !== "object" ||
    gainNames.some(
      (name) =>
        typeof (gains as Record<string, unknown>)[name] !== "number" ||
        !Number.isFinite((gains as Record<string, number>)[name]),
    )
  ) {
    throw new Error("All eight gains must be finite numbers.");
  }
  const scaledGains = gainNames.map((name) =>
    Math.round(
      (gains as Record<(typeof gainNames)[number], number>)[name] * gainScale,
    ),
  );
  if (
    scaledGains.some(
      (value) =>
        !Number.isSafeInteger(value) ||
        value < minimumSignedInteger ||
        value > maximumSignedInteger,
    )
  ) {
    throw new Error("Scaled gains must fit in signed 32-bit integers.");
  }
  return `D1,G,${[motorId, ...scaledGains].join(",")}\n`;
}
