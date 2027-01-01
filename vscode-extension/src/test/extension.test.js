const assert = require("node:assert/strict");
const { EventEmitter } = require("node:events");
const fs = require("node:fs/promises");
const Module = require("node:module");
const path = require("node:path");
const test = require("node:test");

const extensionRoot = path.resolve(__dirname, "../..");
const repositoryRoot = path.resolve(extensionRoot, "..");
const originalLoad = Module._load;
const originalSpawn = require("node:child_process").spawn;
let spawnCalls = [];
let spawnBehavior = { output: "", exitCode: 0 };

class Range {
  constructor(startLine, startColumn, endLine, endColumn) {
    Object.assign(this, { startLine, startColumn, endLine, endColumn });
  }
}

class Diagnostic {
  constructor(range, message, severity) {
    Object.assign(this, { range, message, severity });
  }
}

const commands = new Map();
const statusItems = [];
const outputChannels = [];
const diagnosticCollections = [];
const informationMessages = [];
const vscodeMock = {
  Diagnostic,
  DiagnosticSeverity: { Error: 0, Warning: 1, Information: 2 },
  Range,
  StatusBarAlignment: { Right: 2 },
  ViewColumn: { Beside: 2 },
  Uri: { file: (fsPath) => ({ fsPath }) },
  commands: {
    registerCommand: (name, handler) => {
      commands.set(name, handler);
      return { dispose() {} };
    },
  },
  languages: {
    createDiagnosticCollection: () => {
      const values = new Map();
      const collection = {
        values,
        clear: () => values.clear(),
        set: (uri, items) => values.set(uri.fsPath, items),
        dispose() {},
      };
      diagnosticCollections.push(collection);
      return collection;
    },
  },
  window: {
    showOpenDialog: async () => undefined,
    showQuickPick: async (items) => items[0],
    showInputBox: async () => undefined,
    showWorkspaceFolderPick: async () => undefined,
    showTextDocument: async () => undefined,
    showInformationMessage: (...args) => informationMessages.push(args),
    showErrorMessage: () => undefined,
    showWarningMessage: async () => undefined,
    createOutputChannel: (name) => {
      const lines = [];
      const channel = {
        name,
        lines,
        append: (text) => lines.push(text),
        appendLine: (text) => lines.push(`${text}\n`),
        clear: () => lines.splice(0),
        show() {},
        dispose() {},
      };
      outputChannels.push(channel);
      return channel;
    },
    createStatusBarItem: () => {
      const item = { show() {}, dispose() {} };
      statusItems.push(item);
      return item;
    },
  },
  workspace: {
    workspaceFolders: [],
    openTextDocument: async (uri) => ({ uri }),
  },
};

Module._load = function (request, parent, isMain) {
  if (request === "vscode") {
    return vscodeMock;
  }
  if (request === "serialport") {
    return { SerialPort: class {} };
  }
  if (request === "child_process" || request === "node:child_process") {
    return {
      ...originalLoad.call(this, request, parent, isMain),
      spawn: (...args) => {
        spawnCalls.push(args);
        const child = new EventEmitter();
        child.stdout = new EventEmitter();
        child.stderr = new EventEmitter();
        process.nextTick(() => {
          if (spawnBehavior.output) {
            child.stderr.emit("data", Buffer.from(spawnBehavior.output));
          }
          child.emit("close", spawnBehavior.exitCode, null);
        });
        return child;
      },
    };
  }
  return originalLoad.call(this, request, parent, isMain);
};

function loadCompiled(relativePath) {
  const modulePath = path.join(extensionRoot, "out", relativePath);
  delete require.cache[require.resolve(modulePath)];
  return require(modulePath);
}

function createContext() {
  const values = new Map();
  return {
    extensionPath: extensionRoot,
    subscriptions: [],
    workspaceState: {
      get: (key) => values.get(key),
      update: async (key, value) => values.set(key, value),
      values,
    },
  };
}

test("filters OS serial path candidates without claiming device identity", () => {
  const { filterCandidatePaths, isCandidatePath } = loadCompiled("brain/ports.js");
  assert.deepEqual(
    filterCandidatePaths(
      ["/dev/ttyUSB0", "/dev/ttyACM10", "/dev/ttyACM2"],
      "linux",
    ),
    [
      "candidate (unverified): /dev/ttyACM10",
      "candidate (unverified): /dev/ttyACM2",
    ],
  );
  assert.deepEqual(
    filterCandidatePaths(["COM12", "COM3", "LPT1", "/dev/ttyACM1"], "win32"),
    ["candidate (unverified): COM12", "candidate (unverified): COM3"],
  );
  assert.deepEqual(
    filterCandidatePaths(
      ["/dev/cu.usbserial-1", "/dev/cu.usbmodem42", "/dev/tty.usbmodem1"],
      "darwin",
    ),
    ["candidate (unverified): /dev/cu.usbmodem42"],
  );
  assert.equal(isCandidatePath("/dev/ttyACM0", "freebsd"), false);
});

test("validates D1,S fields and formats scaled D1,G values", () => {
  const { formatGainLine, parseSampleLine } = loadCompiled("brain/protocol.js");
  const line = "D1,S,-2,3,4,-500,600,-700,100000,0,-250000,4,5,6,7,8";
  assert.deepEqual(parseSampleLine(line), [
    -2, 3, 4, -500, 600, -700, 100000, 0, -250000, 4, 5, 6, 7, 8,
  ]);
  assert.equal(parseSampleLine(`${line},9`), undefined);
  assert.equal(parseSampleLine(line.replace(",4,5,6,7,8", ",x,5,6,7,8")), undefined);
  assert.equal(parseSampleLine("D1,G,1,1,2,3,4,5,6,7,8"), undefined);
  assert.equal(parseSampleLine(line.replace(",-2,3,4,", ",-32769,3,4,")), undefined);
  assert.equal(parseSampleLine(line.replace(",-2,3,4,", ",-2,-1,4,")), undefined);
  assert.equal(
    parseSampleLine(line.replace(",-2,3,4,", ",-2,4294967296,4,")),
    undefined,
  );
  assert.equal(
    parseSampleLine(line.replace(",-2,3,4,-500", ",-2,3,4,2147483648")),
    undefined,
  );
  const gains = {
    kP: 1.25,
    kI: -0.5,
    kD: 0,
    kF: 0.0000014,
    kS: 2,
    kV: 3,
    kA: 4,
    kG: 5,
  };
  assert.equal(
    formatGainLine("-2", gains),
    "D1,G,-2,1250000,-500000,0,1,2000000,3000000,4000000,5000000\n",
  );
  assert.throws(() => formatGainLine(32768, gains), /Motor ID/);
  assert.throws(() => formatGainLine(1, { ...gains, kI: Infinity }), /finite/);
  assert.throws(
    () => formatGainLine(1, { ...gains, kP: 2147.483648 }),
    /signed 32-bit/,
  );
});

test("parses GCC errors, warnings, and notes into zero-based diagnostics", () => {
  const { parseCompilerDiagnostics } = loadCompiled("diagnostics.js");
  const parsed = parseCompilerDiagnostics(
    "/project",
    [
      "src/main.cpp:12:7: error: expected ';' before '}' token",
      "src/main.cpp:13:2: warning: unused variable 'value' [-Wunused-variable]",
      "include/doonos.h:4:1: note: included from here",
      "make: *** [build] Error 1",
    ].join("\n"),
  );
  assert.deepEqual(
    parsed.map(({ file, line, column, severity, message }) => ({
      file,
      line,
      column,
      severity,
      message,
    })),
    [
      {
        file: "/project/src/main.cpp",
        line: 11,
        column: 6,
        severity: "error",
        message: "expected ';' before '}' token",
      },
      {
        file: "/project/src/main.cpp",
        line: 12,
        column: 1,
        severity: "warning",
        message: "unused variable 'value' [-Wunused-variable]",
      },
      {
        file: "/project/include/doonos.h",
        line: 3,
        column: 0,
        severity: "information",
        message: "included from here",
      },
    ],
  );
});

test("persists selected slot and updates the status bar", async () => {
  commands.clear();
  statusItems.splice(0);
  vscodeMock.workspace.workspaceFolders = [];
  const extension = loadCompiled("extension.js");
  const context = createContext();
  extension.activate(context);
  const status = statusItems.at(-1);
  assert.equal(status.text, "$(symbol-number) Slot —");
  assert.equal(status.tooltip, "Choose a DOONOS program slot");

  vscodeMock.window.showQuickPick = async (items) => items[2];
  assert.equal(await commands.get("doonos.selectSlot")(), 3);
  assert.equal(context.workspaceState.values.get("doonos.selectedSlot"), 3);
  assert.equal(status.text, "$(symbol-number) Slot 3");
  assert.equal(status.tooltip, "DOONOS program slot 3; click to change");
});

test("build maps GCC diagnostics and reports object-only output accurately", async () => {
  commands.clear();
  diagnosticCollections.splice(0);
  spawnCalls = [];
  vscodeMock.workspace.workspaceFolders = [{ uri: { fsPath: repositoryRoot } }];
  const extension = loadCompiled("extension.js");
  extension.activate(createContext());
  const channel = outputChannels.at(-1);
  const diagnostics = diagnosticCollections.at(-1);
  spawnBehavior = {
    output:
      "src/example.cpp:8:4: error: bad token\ninclude/doonos.h:2:1: warning: caution\n",
    exitCode: 1,
  };
  const result = await commands.get("doonos.build")();
  assert.equal(result.exitCode, 1);
  assert.equal(
    diagnostics.values.get(path.join(repositoryRoot, "src/example.cpp"))[0]
      .message,
    "bad token",
  );
  assert.equal(
    diagnostics.values.get(path.join(repositoryRoot, "include/doonos.h"))[0]
      .severity,
    vscodeMock.DiagnosticSeverity.Warning,
  );
  assert.equal(
    channel.lines.some((line) => line.includes("Build failed with exit code 1")),
    true,
  );

  spawnBehavior = { output: "", exitCode: 0 };
  await commands.get("doonos.build")();
  assert.equal(
    channel.lines.some((line) => line.includes("relocatable object files, not a .bin")),
    true,
  );
  spawnBehavior = { output: "", exitCode: 0 };
});

test("uploader enforces ABI gate and uses the selected project root", async () => {
  spawnCalls = [];
  const { uploadProgram } = loadCompiled("brain/upload.js");
  const output = { show() {}, appendLine() {}, append() {} };
  const previousGuard = process.env.DOONOS_ABI_VALIDATED;
  delete process.env.DOONOS_ABI_VALIDATED;
  await assert.rejects(
    uploadProgram(__filename, 2, repositoryRoot, output),
    /validate the VEXos ABI/,
  );
  assert.equal(spawnCalls.length, 0);

  process.env.DOONOS_ABI_VALIDATED = "1";
  try {
    await uploadProgram(__filename, 2, repositoryRoot, output);
    assert.deepEqual(spawnCalls[0][0], "make");
    assert.deepEqual(spawnCalls[0][1], [
      "-C",
      repositoryRoot,
      "upload",
      `BIN=${__filename.replace(/\\/g, "/")}`,
      "SLOT=2",
    ]);
    await assert.rejects(
      uploadProgram(__filename, 2, __dirname, output),
      /Makefile/,
    );
    assert.equal(spawnCalls.length, 1);
  } finally {
    if (previousGuard === undefined) {
      delete process.env.DOONOS_ABI_VALIDATED;
    } else {
      process.env.DOONOS_ABI_VALIDATED = previousGuard;
    }
  }
});

test("New Project generates templates and copies SDK source files", async () => {
  commands.clear();
  const destination = path.join(extensionRoot, ".test-output", "new-project");
  await fs.rm(destination, { recursive: true, force: true });
  informationMessages.splice(0);
  vscodeMock.workspace.workspaceFolders = [{ uri: { fsPath: repositoryRoot } }];
  vscodeMock.window.showOpenDialog = async () => [{ fsPath: destination }];
  const extension = loadCompiled("extension.js");
  extension.activate(createContext());
  try {
    await commands.get("doonos.newProject")();
    const expectedFiles = [
      "main.cpp",
      "Makefile",
      ".vscode/c_cpp_properties.json",
      "include/doonos.h",
      "include/doonos/telemetry.hpp",
      "src/telemetry.cpp",
    ];
    for (const file of expectedFiles) {
      await fs.access(path.join(destination, file));
    }
    const makefile = await fs.readFile(path.join(destination, "Makefile"), "utf8");
    assert.match(makefile, /build:.*SDK_OBJECTS/);
    assert.match(makefile, /-c \$< -o \$@/);
    assert.doesNotMatch(makefile, /\.bin/);
    assert.match(
      informationMessages.at(-1)[0],
      /local SDK copy.*emits object files, not a \.bin image/,
    );
  } finally {
    await fs.rm(path.join(extensionRoot, ".test-output"), {
      recursive: true,
      force: true,
    });
  }
});

test.after(() => {
  Module._load = originalLoad;
  require("node:child_process").spawn = originalSpawn;
});
