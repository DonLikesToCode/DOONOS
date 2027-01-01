import { spawn } from "child_process";
import { access, stat } from "fs/promises";
import { constants } from "fs";
import { resolve } from "path";
import * as vscode from "vscode";
import {
  makeCommand,
  maximumProgramSlot,
  minimumProgramSlot,
  uploadTarget,
} from "../config";

function makeSafeBinPath(binPath: string): string {
  const absolutePath = resolve(binPath).replace(/\\/g, "/");
  if (/["$`\r\n]/.test(absolutePath)) {
    throw new Error("the program path contains characters unsupported by the upload recipe");
  }
  return absolutePath;
}

export async function uploadProgram(
  binPath: string,
  slot: number,
  projectRoot: string,
  output: vscode.OutputChannel,
): Promise<void> {
  if (process.env.DOONOS_ABI_VALIDATED !== "1") {
    throw new Error(
      "upload refused: validate the VEXos ABI and set DOONOS_ABI_VALIDATED=1 first",
    );
  }
  if (
    !Number.isInteger(slot) ||
    slot < minimumProgramSlot ||
    slot > maximumProgramSlot
  ) {
    throw new Error(
      `slot must be an integer from ${minimumProgramSlot} through ${maximumProgramSlot}`,
    );
  }

  const programPath = makeSafeBinPath(binPath);
  if (!(await stat(programPath)).isFile()) {
    throw new Error("the program path must refer to a file");
  }
  const root = resolve(projectRoot);
  await access(resolve(root, "Makefile"), constants.R_OK);
  output.show(true);
  output.appendLine(`running the guarded project upload target in ${root}`);

  await new Promise<void>((resolvePromise, rejectPromise) => {
    const child = spawn(
      makeCommand,
      ["-C", root, uploadTarget, `BIN=${programPath}`, `SLOT=${slot}`],
      { env: process.env, stdio: ["ignore", "pipe", "pipe"] },
    );
    child.stdout?.on("data", (chunk: Buffer) => output.append(chunk.toString()));
    child.stderr?.on("data", (chunk: Buffer) => output.append(chunk.toString()));
    child.once("error", rejectPromise);
    child.once("close", (code, signal) => {
      if (code === 0) {
        resolvePromise();
      } else {
        rejectPromise(
          new Error(
            `upload failed${signal ? ` (${signal})` : ` with exit code ${code}`}`,
          ),
        );
      }
    });
  });
}
