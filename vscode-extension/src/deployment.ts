import * as vscode from "vscode";
import { runBuild, selectWorkspaceRoot } from "./build";
import { chooseSlot } from "./slots";

interface BrainApi {
  uploadProgram(
    binPath: string,
    slot: number,
    projectRoot: string,
    output: vscode.OutputChannel,
  ): Promise<void>;
  openBrainTerminal(output: vscode.OutputChannel): Promise<void>;
  openLiveTuningPanel(
    context: vscode.ExtensionContext,
    output: vscode.OutputChannel,
  ): void;
}

export async function buildAndUpload(
  context: vscode.ExtensionContext,
  slotStatus: vscode.StatusBarItem,
  output: vscode.OutputChannel,
  diagnostics: vscode.DiagnosticCollection,
): Promise<void> {
  const root = await selectWorkspaceRoot();
  if (!root) {
    return;
  }
  const result = await runBuild(root, output, diagnostics);
  if (result.exitCode !== 0) {
    return;
  }

  output.appendLine(
    "The existing build target emits relocatable .o objects, not a .bin image. Select a separately produced, validated V5 .bin image to upload.",
  );
  const selection = await vscode.window.showOpenDialog({
    canSelectFiles: true,
    canSelectFolders: false,
    canSelectMany: false,
    defaultUri: vscode.Uri.file(root),
    filters: { "V5 program image": ["bin"] },
    openLabel: "Select Existing .bin Image",
  });
  const binPath = selection?.[0]?.fsPath;
  if (!binPath) {
    output.appendLine("Upload cancelled; no program image was selected.");
    return;
  }

  const api = loadBrainApi(output);
  if (!api) {
    return;
  }
  try {
    const slot = await chooseSlot(context, slotStatus);
    if (slot === undefined) {
      output.appendLine("Upload cancelled; no program slot was selected.");
      return;
    }
    await api.uploadProgram(binPath, slot, root, output);
    output.appendLine(
      "The upload helper completed. Deployment status was not independently verified by this extension.",
    );
  } catch (error) {
    output.appendLine(`Upload helper failed: ${errorText(error)}`);
    vscode.window.showErrorMessage(`Upload failed: ${errorText(error)}`);
  }
}

export async function showBrainTerminal(
  output: vscode.OutputChannel,
): Promise<void> {
  const api = loadBrainApi(output);
  if (!api) {
    return;
  }
  try {
    output.show(true);
    await api.openBrainTerminal(output);
  } catch (error) {
    output.appendLine(`Brain Terminal failed: ${errorText(error)}`);
    vscode.window.showErrorMessage(`Brain Terminal failed: ${errorText(error)}`);
  }
}

export function showLiveTuning(
  context: vscode.ExtensionContext,
  output: vscode.OutputChannel,
): void {
  const api = loadBrainApi(output);
  if (!api) {
    return;
  }
  api.openLiveTuningPanel(context, output);
}

function loadBrainApi(output: vscode.OutputChannel): BrainApi | undefined {
  try {
    const api = require("./brain") as Partial<BrainApi>;
    if (
      typeof api.uploadProgram !== "function" ||
      typeof api.openBrainTerminal !== "function" ||
      typeof api.openLiveTuningPanel !== "function"
    ) {
      throw new Error("the Brain module does not implement the expected API");
    }
    return api as BrainApi;
  } catch (error) {
    output.appendLine(
      `Brain integration is unavailable: ${errorText(error)}. Expected uploadProgram, openBrainTerminal, and openLiveTuningPanel exports.`,
    );
    vscode.window.showErrorMessage(
      "Brain integration is unavailable. No upload or terminal operation was started.",
    );
    return undefined;
  }
}

function errorText(error: unknown): string {
  return error instanceof Error ? error.message : String(error);
}
