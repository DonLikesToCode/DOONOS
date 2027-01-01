import { SerialPort } from "serialport";
import * as vscode from "vscode";
import { candidatePortPath, detectBrainPorts } from "./ports";

let activePort: SerialPort | undefined;

function closePort(port: SerialPort): Promise<void> {
  if (!port.isOpen) {
    return Promise.resolve();
  }
  return new Promise((resolvePromise, rejectPromise) => {
    port.close((error) => (error ? rejectPromise(error) : resolvePromise()));
  });
}

export async function openBrainTerminal(
  output: vscode.OutputChannel,
): Promise<void> {
  const candidates = await detectBrainPorts();
  const stopLabel = "stop current serial stream";
  if (candidates.length === 0) {
    if (activePort) {
      const stop = await vscode.window.showQuickPick([stopLabel], {
        placeHolder: "no candidate ports found",
      });
      if (stop === stopLabel) {
        const previous = activePort;
        activePort = undefined;
        await closePort(previous);
        output.appendLine("serial stream stopped");
      }
      return;
    }
    void vscode.window.showInformationMessage(
      "No candidate serial ports found. Candidates are not verified brain devices.",
    );
    return;
  }

  const selected = await vscode.window.showQuickPick(
    [
      ...(activePort ? [{ label: stopLabel }] : []),
      ...candidates.map((candidate) => ({
        label: candidate,
        description: "candidate only; device identity is unverified",
      })),
    ],
    { placeHolder: "choose a candidate serial port" },
  );
  if (!selected) {
    return;
  }
  if (selected.label === stopLabel) {
    const previous = activePort;
    activePort = undefined;
    if (previous) {
      await closePort(previous);
      output.appendLine("serial stream stopped");
    }
    return;
  }
  const path = candidatePortPath(selected.label);
  if (!path) {
    return;
  }

  const baudText = await vscode.window.showInputBox({
    prompt: "enter the serial baud rate",
    placeHolder: "baud rate",
    validateInput: (value) =>
      /^\d+$/.test(value) && Number.isSafeInteger(Number(value)) && Number(value) > 0
        ? undefined
        : "enter a positive integer baud rate",
  });
  if (baudText === undefined) {
    return;
  }
  const baudRate = Number(baudText);

  if (activePort) {
    const previous = activePort;
    activePort = undefined;
    await closePort(previous);
  }

  const port = new SerialPort({ path, baudRate, autoOpen: false });
  port.on("data", (data: Buffer) => output.append(data.toString("utf8")));
  port.on("error", (error: Error) =>
    output.appendLine(`serial port error: ${error.message}`),
  );
  port.on("close", () => {
    if (activePort === port) {
      activePort = undefined;
      output.appendLine("serial stream closed");
    }
  });

  await new Promise<void>((resolvePromise, rejectPromise) => {
    port.open((error) => (error ? rejectPromise(error) : resolvePromise()));
  });
  activePort = port;
  output.show(true);
  output.appendLine(`streaming from ${path} at ${baudRate} baud`);
}
