import { spawn } from "node:child_process";
import * as vscode from "vscode";
import { buildTarget, makeCommand } from "./config";
import { parseCompilerDiagnostics } from "./diagnostics";

interface BuildResult {
  exitCode: number;
  output: string;
}

export async function buildProject(
  output: vscode.OutputChannel,
  diagnostics: vscode.DiagnosticCollection,
): Promise<BuildResult | undefined> {
  const root = await selectWorkspaceRoot();
  if (!root) {
    return undefined;
  }
  return runBuild(root, output, diagnostics);
}

export async function runBuild(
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
    const process = spawn(makeCommand, [buildTarget], {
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

export async function selectWorkspaceRoot(): Promise<string | undefined> {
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
