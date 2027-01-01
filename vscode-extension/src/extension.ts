import * as vscode from "vscode";
import { spawn } from "node:child_process";
import * as fs from "node:fs/promises";
import * as path from "node:path";
import { parseCompilerDiagnostics } from "./diagnostics";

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

interface BuildResult {
  exitCode: number;
  output: string;
}

const slots = Array.from({ length: 8 }, (_, index) => index + 1);
const selectedSlotKey = "doonos.selectedSlot";

export function activate(context: vscode.ExtensionContext): void {
  const output = vscode.window.createOutputChannel("DOONOS");
  const diagnostics = vscode.languages.createDiagnosticCollection("doonos");
  const slotStatus = vscode.window.createStatusBarItem(
    vscode.StatusBarAlignment.Right,
    100,
  );
  slotStatus.command = "doonos.selectSlot";
  context.subscriptions.push(output, diagnostics, slotStatus);
  updateSlotStatus(slotStatus, context.workspaceState.get(selectedSlotKey));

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

async function createProject(context: vscode.ExtensionContext): Promise<void> {
  const selection = await vscode.window.showOpenDialog({
    canSelectFiles: false,
    canSelectFolders: true,
    canSelectMany: false,
    openLabel: "Create Project Here",
  });
  const destination = selection?.[0];
  if (!destination) {
    return;
  }

  const target = destination.fsPath;
  try {
    const sdkRoot = await selectSdkRoot(context);
    if (!sdkRoot) {
      return;
    }
    const sdkFiles = [
      ...(await collectFiles(path.join(sdkRoot, "include"))).map((file) =>
        path.join("include", file),
      ),
      ...(await collectFiles(path.join(sdkRoot, "src"))).map((file) =>
        path.join("src", file),
      ),
    ];
    const generatedFiles = [
      "main.cpp",
      "Makefile",
      ".vscode/c_cpp_properties.json",
      ...sdkFiles,
    ];
    const existing = await Promise.all(
      generatedFiles.map(async (name) => {
        try {
          await fs.access(path.join(target, name));
          return name;
        } catch {
          return undefined;
        }
      }),
    );
    const collisions = existing.filter((name): name is string => !!name);
    if (collisions.length > 0) {
      vscode.window.showErrorMessage(
        `Project files already exist: ${collisions.join(", ")}.`,
      );
      return;
    }

    await fs.mkdir(target, { recursive: true });
    for (const directory of ["include", "src", ".vscode"]) {
      await fs.mkdir(path.join(target, directory), { recursive: true });
    }
    for (const file of sdkFiles) {
      const directory = file.startsWith("include")
        ? path.join(sdkRoot, "include")
        : path.join(sdkRoot, "src");
      const relative = path.relative(
        file.startsWith("include")
          ? path.join("include")
          : path.join("src"),
        file,
      );
      await fs.mkdir(path.dirname(path.join(target, file)), {
        recursive: true,
      });
      await fs.copyFile(path.join(directory, relative), path.join(target, file));
    }
    for (const name of ["main.cpp", "Makefile"]) {
      await fs.copyFile(
        path.join(context.extensionPath, "templates", name),
        path.join(target, name),
      );
    }
    await fs.copyFile(
      path.join(
        context.extensionPath,
        "templates",
        "c_cpp_properties.json",
      ),
      path.join(target, ".vscode", "c_cpp_properties.json"),
    );
    const document = await vscode.workspace.openTextDocument(
      vscode.Uri.file(path.join(target, "main.cpp")),
    );
    await vscode.window.showTextDocument(document);
    vscode.window.showInformationMessage(
      "DOONOS project created with a local SDK copy. The build target emits object files, not a .bin image.",
    );
  } catch (error) {
    vscode.window.showErrorMessage(`Could not create project: ${errorText(error)}`);
  }
}

async function buildProject(
  output: vscode.OutputChannel,
  diagnostics: vscode.DiagnosticCollection,
): Promise<BuildResult | undefined> {
  const root = await selectWorkspaceRoot();
  if (!root) {
    return undefined;
  }
  return runBuild(root, output, diagnostics);
}

async function runBuild(
  root: string,
  output: vscode.OutputChannel,
  diagnostics: vscode.DiagnosticCollection,
): Promise<BuildResult> {
  diagnostics.clear();
  output.clear();
  output.appendLine(`Building ${root}`);
  output.show(true);

  const result = await new Promise<BuildResult>((resolve) => {
    let captured = "";
    let settled = false;
    const process = spawn("make", ["build"], {
      cwd: root,
      shell: false,
    });

    const append = (chunk: Buffer): void => {
      const text = chunk.toString();
      captured += text;
      output.append(text);
    };
    process.stdout.on("data", append);
    process.stderr.on("data", append);
    process.on("error", (error) => {
      if (!settled) {
        settled = true;
        captured += `${error.message}\n`;
        output.appendLine(error.message);
        resolve({ exitCode: -1, output: captured });
      }
    });
    process.on("close", (code) => {
      if (!settled) {
        settled = true;
        resolve({ exitCode: code ?? -1, output: captured });
      }
    });
  });

  collectDiagnostics(root, result.output, diagnostics);
  if (result.exitCode === 0) {
    output.appendLine(
      "Build completed. The Makefile build target emits relocatable object files, not a .bin program image.",
    );
  } else {
    output.appendLine(`Build failed with exit code ${result.exitCode}.`);
  }
  return result;
}

function collectDiagnostics(
  root: string,
  text: string,
  collection: vscode.DiagnosticCollection,
): void {
  const byFile = new Map<string, vscode.Diagnostic[]>();
  for (const item of parseCompilerDiagnostics(root, text)) {
    const severity =
      item.severity === "error"
        ? vscode.DiagnosticSeverity.Error
        : item.severity === "warning"
          ? vscode.DiagnosticSeverity.Warning
          : vscode.DiagnosticSeverity.Information;
    const diagnostic = new vscode.Diagnostic(
      new vscode.Range(item.line, item.column, item.line, item.column),
      item.message,
      severity,
    );
    const existing = byFile.get(item.file) ?? [];
    existing.push(diagnostic);
    byFile.set(item.file, existing);
  }
  for (const [file, items] of byFile) {
    collection.set(vscode.Uri.file(file), items);
  }
}

async function buildAndUpload(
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

async function chooseSlot(
  context: vscode.ExtensionContext,
  statusBar?: vscode.StatusBarItem,
): Promise<number | undefined> {
  const selected = await vscode.window.showQuickPick(
    slots.map((slot) => ({
      label: `Slot ${slot}`,
      description: slot === context.workspaceState.get(selectedSlotKey) ? "selected" : "",
      slot,
    })),
    { placeHolder: "Choose a Brain program slot (1–8)" },
  );
  if (!selected) {
    return undefined;
  }
  await context.workspaceState.update(selectedSlotKey, selected.slot);
  if (statusBar) {
    updateSlotStatus(statusBar, selected.slot);
  }
  return selected.slot;
}

async function showBrainTerminal(output: vscode.OutputChannel): Promise<void> {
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

function showLiveTuning(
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

async function selectWorkspaceRoot(): Promise<string | undefined> {
  const folders = vscode.workspace.workspaceFolders;
  if (!folders || folders.length === 0) {
    vscode.window.showErrorMessage("Open a DOONOS project folder first.");
    return undefined;
  }
  if (folders.length === 1) {
    return folders[0].uri.fsPath;
  }
  const selected = await vscode.window.showWorkspaceFolderPick({
    placeHolder: "Choose the project to build",
  });
  return selected?.uri.fsPath;
}

async function selectSdkRoot(
  context: vscode.ExtensionContext,
): Promise<string | undefined> {
  const discovered = await findSdkRoot(context);
  if (discovered) {
    return discovered;
  }
  const selection = await vscode.window.showOpenDialog({
    canSelectFiles: false,
    canSelectFolders: true,
    canSelectMany: false,
    openLabel: "Select DOONOS SDK Root",
  });
  const root = selection?.[0]?.fsPath;
  if (!root) {
    return undefined;
  }
  if (!(await isSdkRoot(root))) {
    vscode.window.showErrorMessage(
      "The selected folder must contain include/doonos.h, include/doonos/, and src/.",
    );
    return undefined;
  }
  return root;
}

async function findSdkRoot(
  context: vscode.ExtensionContext,
): Promise<string | undefined> {
  const starts = [
    ...(vscode.workspace.workspaceFolders ?? []).map((folder) =>
      folder.uri.fsPath,
    ),
    context.extensionPath,
  ];
  const seen = new Set<string>();
  for (const start of starts) {
    let directory = start;
    while (!seen.has(directory)) {
      seen.add(directory);
      if (await isSdkRoot(directory)) {
        return directory;
      }
      const parent = path.dirname(directory);
      if (parent === directory) {
        break;
      }
      directory = parent;
    }
  }
  return undefined;
}

async function isSdkRoot(directory: string): Promise<boolean> {
  try {
    await Promise.all([
      fs.access(path.join(directory, "include", "doonos.h")),
      fs.access(path.join(directory, "include", "doonos")),
      fs.access(path.join(directory, "src")),
    ]);
    return true;
  } catch {
    return false;
  }
}

async function collectFiles(directory: string): Promise<string[]> {
  const entries = await fs.readdir(directory, { withFileTypes: true });
  const files: string[] = [];
  for (const entry of entries) {
    const relative = entry.name;
    const fullPath = path.join(directory, relative);
    if (entry.isDirectory()) {
      for (const nested of await collectFiles(fullPath)) {
        files.push(path.join(relative, nested));
      }
    } else if (entry.isFile()) {
      files.push(relative);
    }
  }
  return files;
}

function updateSlotStatus(
  statusBar: vscode.StatusBarItem,
  selected: unknown,
): void {
  const slot = typeof selected === "number" && slots.includes(selected)
    ? selected
    : undefined;
  statusBar.text = `$(symbol-number) Slot ${slot ?? "—"}`;
  statusBar.tooltip = slot
    ? `DOONOS program slot ${slot}; click to change`
    : "Choose a DOONOS program slot";
  statusBar.show();
}

function errorText(error: unknown): string {
  return error instanceof Error ? error.message : String(error);
}
