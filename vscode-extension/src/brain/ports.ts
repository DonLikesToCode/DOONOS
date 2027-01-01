import { SerialPort } from "serialport";
import {
  candidatePortPatterns,
  candidatePortPrefix,
} from "../config";

export function isCandidatePath(
  path: string,
  platform: NodeJS.Platform = process.platform,
): boolean {
  return candidatePortPatterns[platform]?.test(path) ?? false;
}

export function filterCandidatePaths(
  paths: string[],
  platform: NodeJS.Platform = process.platform,
): string[] {
  return paths
    .filter((path) => isCandidatePath(path, platform))
    .sort()
    .map((path) => `${candidatePortPrefix}${path}`);
}

export async function detectBrainPorts(): Promise<string[]> {
  const ports = await SerialPort.list();
  return filterCandidatePaths(ports.map(({ path }) => path));
}

export function candidatePortPath(candidate: string): string | undefined {
  return candidate.startsWith(candidatePortPrefix)
    ? candidate.slice(candidatePortPrefix.length)
    : undefined;
}
