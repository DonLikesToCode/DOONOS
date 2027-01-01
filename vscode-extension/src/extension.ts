import * as vscode from "vscode";
import { buildProject } from "./build";
import { slotStatusPriority, selectedProgramSlotKey } from "./config";
import {
  buildAndUpload,
  showBrainTerminal,
  showLiveTuning,
} from "./deployment";
import { createProject } from "./project";
import { chooseSlot, updateSlotStatus } from "./slots";

export function activate(context: vscode.ExtensionContext): void {
  const output = vscode.window.createOutputChannel("DOONOS");
  const diagnostics = vscode.languages.createDiagnosticCollection("doonos");
  const slotStatus = vscode.window.createStatusBarItem(
    vscode.StatusBarAlignment.Right,
    slotStatusPriority,
  );
  slotStatus.command = "doonos.selectSlot";
  context.subscriptions.push(output, diagnostics, slotStatus);
  updateSlotStatus(
    slotStatus,
    context.workspaceState.get(selectedProgramSlotKey),
  );

  context.subscriptions.push(
    vscode.commands.registerCommand("doonos.newProject", () =>
      createProject(context),
    ),
    vscode.commands.registerCommand("doonos.build", () =>
      buildProject(output, diagnostics),
    ),
    vscode.commands.registerCommand("doonos.buildUpload", async () =>
      buildAndUpload(context, slotStatus, output, diagnostics),
    ),
    vscode.commands.registerCommand("doonos.selectSlot", () =>
      chooseSlot(context, slotStatus),
    ),
    vscode.commands.registerCommand("doonos.brainTerminal", async () =>
      showBrainTerminal(output),
    ),
    vscode.commands.registerCommand("doonos.liveTuning", () =>
      showLiveTuning(context, output),
    ),
  );
}

export function deactivate(): void {}
