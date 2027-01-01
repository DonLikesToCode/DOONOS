import { SerialPort } from "serialport";

const candidatePrefix = "candidate (unverified): ";

export function isCandidatePath(
  path: string,
  platform: NodeJS.Platform = process.platform,
): boolean {
  switch (platform) {
    case "darwin":
      return /^\/dev\/cu\.usbmodem/i.test(path);
    case "win32":
      return /^COM\d+$/i.test(path);
    case "linux":
      return /^\/dev\/ttyACM\d+$/i.test(path);
    default:
      return false;
  }
}

export function filterCandidatePaths(
  paths: string[],
  platform: NodeJS.Platform = process.platform,
): string[] {
  return paths
    .filter((path) => isCandidatePath(path, platform))
    .sort()
    .map((path) => `${candidatePrefix}${path}`);
}

export async function detectBrainPorts(): Promise<string[]> {
  const ports = await SerialPort.list();
  return filterCandidatePaths(ports.map(({ path }) => path));
}

export function candidatePortPath(candidate: string): string | undefined {
  return candidate.startsWith(candidatePrefix)
    ? candidate.slice(candidatePrefix.length)
    : undefined;
}
