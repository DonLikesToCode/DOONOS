import * as fs from "node:fs/promises";
import * as path from "node:path";
import * as vscode from "vscode";

export async function createProject(
  context: vscode.ExtensionContext,
): Promise<void> {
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

function errorText(error: unknown): string {
  return error instanceof Error ? error.message : String(error);
}
