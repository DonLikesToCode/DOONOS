import { randomBytes } from "node:crypto";
import { SerialPort } from "serialport";
import * as vscode from "vscode";
import { candidatePortPath, detectBrainPorts } from "./ports";
import {
  formatGainLine,
  gainNames,
  gainScale,
  parseSampleLine,
} from "./protocol";
import { liveSampleLimit, serialLineBufferLimit } from "../config";

const motorIdField = 0;
const firstGainField = 6;

export function openLiveTuningPanel(
  context: vscode.ExtensionContext,
  output: vscode.OutputChannel,
): void {
  const panel = vscode.window.createWebviewPanel(
    "doonos.liveTuning",
    "DOONOS Live PID/FF Tuning",
    vscode.ViewColumn.Beside,
    { enableScripts: true },
  );
  panel.webview.html = getHtml(panel.webview);

  let activePort: SerialPort | undefined;
  let activeCandidateLabel: string | undefined;
  let lineBuffer = "";
  let confirmedGainWrite = false;

  const post = (message: Record<string, unknown>): void => {
    void panel.webview.postMessage(message);
  };

  const closePort = async (): Promise<void> => {
    const port = activePort;
    activePort = undefined;
    activeCandidateLabel = undefined;
    lineBuffer = "";
    confirmedGainWrite = false;
    if (port?.isOpen) {
      await new Promise<void>((resolve, reject) => {
        port.close((error) => (error ? reject(error) : resolve()));
      });
    }
    post({ type: "connection", connected: false });
  };

  const refreshPorts = async (): Promise<void> => {
    try {
      post({ type: "ports", ports: await detectBrainPorts() });
    } catch (error) {
      post({
        type: "error",
        message: `Could not list candidate ports: ${errorText(error)}`,
      });
    }
  };

  const connect = async (candidate: unknown, baud: unknown): Promise<void> => {
    const candidateLabel =
      typeof candidate === "string" ? candidate : undefined;
    const devicePath = candidateLabel
      ? candidatePortPath(candidateLabel)
      : undefined;
    const baudRate =
      typeof baud === "number" ? baud : Number(String(baud ?? ""));
    if (
      !candidateLabel ||
      !devicePath ||
      !Number.isSafeInteger(baudRate) ||
      baudRate <= 0
    ) {
      post({ type: "error", message: "Select a candidate port and enter a positive integer baud rate." });
      return;
    }

    try {
      if (!(await detectBrainPorts()).includes(candidateLabel)) {
        throw new Error("the selected candidate is no longer listed");
      }
      await closePort();
      const port = new SerialPort({
        path: devicePath,
        baudRate,
        autoOpen: false,
      });
      port.on("data", (data: Buffer) => {
        lineBuffer += data.toString("utf8");
        if (lineBuffer.length > serialLineBufferLimit) {
          lineBuffer = "";
          post({ type: "error", message: "Serial line exceeded the buffer limit." });
          return;
        }
        const lines = lineBuffer.split(/\r?\n/);
        lineBuffer = lines.pop() ?? "";
        for (const line of lines) {
          consumeLine(line);
        }
      });
      port.on("error", (error: Error) => {
        confirmedGainWrite = false;
        output.appendLine(`Live tuning serial error: ${error.message}`);
        post({ type: "error", message: error.message });
      });
      port.on("close", () => {
        if (activePort === port) {
          activePort = undefined;
          activeCandidateLabel = undefined;
          confirmedGainWrite = false;
          post({ type: "connection", connected: false });
        }
      });
      await new Promise<void>((resolve, reject) => {
        port.open((error) => (error ? reject(error) : resolve()));
      });
      activePort = port;
      activeCandidateLabel = candidateLabel;
      lineBuffer = "";
      output.appendLine(`Live tuning connected to ${devicePath} at ${baudRate} baud.`);
      post({
        type: "connection",
        connected: true,
        candidate: candidateLabel,
        baudRate,
      });
    } catch (error) {
      post({ type: "error", message: `Could not connect: ${errorText(error)}` });
    }
  };

  const consumeLine = (line: string): void => {
    if (!line.startsWith("D1,S,")) {
      return;
    }
    const values = parseSampleLine(line);
    if (!values) {
      post({
        type: "error",
        message: "Ignored D1,S line; expected exactly 14 integer fields.",
      });
      return;
    }
    post({ type: "sample", values });
  };

  const sendGains = async (
    motorIdValue: unknown,
    gains: unknown,
  ): Promise<void> => {
    const port = activePort;
    if (!port?.isOpen) {
      post({ type: "error", message: "Connect to a candidate serial port before sending gains." });
      return;
    }
    let line: string;
    try {
      line = formatGainLine(motorIdValue, gains);
    } catch (error) {
      post({ type: "error", message: errorText(error) });
      return;
    }
    if (!confirmedGainWrite) {
      const confirmation = await vscode.window.showWarningMessage(
        `The selected serial path ${activeCandidateLabel ?? "is unknown"} has unverified device identity and protocol. Changing gains can move hardware. Confirm before sending D1,G gains.`,
        { modal: true },
        "Send gains",
      );
      if (confirmation !== "Send gains") {
        return;
      }
    }
    if (activePort !== port || !port.isOpen) {
      post({ type: "error", message: "The serial connection closed before gains could be sent." });
      return;
    }
    await new Promise<void>((resolve, reject) => {
      let settled = false;
      const finish = (error?: Error | null): void => {
        if (settled) {
          return;
        }
        settled = true;
        port.removeListener("error", onError);
        port.removeListener("close", onClose);
        if (error) {
          reject(error);
        } else {
          resolve();
        }
      };
      const onError = (error: Error): void => finish(error);
      const onClose = (): void =>
        finish(new Error("serial port closed before the gain write completed"));
      port.once("error", onError);
      port.once("close", onClose);
      try {
        port.write(line, (error) => finish(error));
      } catch (error) {
        finish(error instanceof Error ? error : new Error(String(error)));
      }
    })
      .then(() => {
        confirmedGainWrite = true;
        post({ type: "sent" });
      })
      .catch((error: unknown) =>
        post({ type: "error", message: `Could not send gains: ${errorText(error)}` }),
      );
  };

  panel.webview.onDidReceiveMessage(async (message: unknown) => {
    if (!message || typeof message !== "object") {
      return;
    }
    const request = message as Record<string, unknown>;
    switch (request.type) {
      case "ready":
      case "refresh":
        await refreshPorts();
        break;
      case "connect":
        await connect(request.candidate, request.baud);
        break;
      case "disconnect":
        try {
          await closePort();
        } catch (error) {
          post({ type: "error", message: `Could not close port: ${errorText(error)}` });
        }
        break;
      case "sendGains":
        await sendGains(request.motorId, request.gains);
        break;
    }
  });

  panel.onDidDispose(() => {
    void closePort().catch((error: unknown) => {
      output.appendLine(`Live tuning port close failed: ${errorText(error)}`);
    });
  });

  context.subscriptions.push(panel);
}

function getHtml(webview: vscode.Webview): string {
  const nonce = randomBytes(16).toString("base64");
  const script = `
    const vscode = acquireVsCodeApi();
    const portSelect = document.getElementById("port");
    const baudInput = document.getElementById("baud");
    const motorIdInput = document.getElementById("motorId");
    const status = document.getElementById("status");
    const message = document.getElementById("message");
    const canvas = document.getElementById("graph");
    const context = canvas.getContext("2d");
    const samples = [];
    const gainNames = ${JSON.stringify(gainNames)};
    const palette = ["#00a3ff", "#ff8c42", "#a77dff", "#21b57a", "#ed4d73", "#a3a83b", "#4db9b5", "#dc66cb"];

    function drawGraph() {
      const ratio = window.devicePixelRatio || 1;
      const width = canvas.clientWidth;
      const height = canvas.clientHeight;
      canvas.width = Math.max(1, Math.floor(width * ratio));
      canvas.height = Math.max(1, Math.floor(height * ratio));
      context.setTransform(ratio, 0, 0, ratio, 0, 0);
      context.clearRect(0, 0, width, height);
      context.strokeStyle = getComputedStyle(document.body).getPropertyValue("--vscode-panel-border");
      context.lineWidth = 1;
      for (let index = 0; index <= 4; index += 1) {
        const y = 12 + (height - 32) * index / 4;
        context.beginPath();
        context.moveTo(42, y);
        context.lineTo(width - 8, y);
        context.stroke();
      }
      if (samples.length < 2) {
        return;
      }
      const seriesCount = Math.max(...samples.map((sample) => sample.length));
      for (let series = 0; series < seriesCount; series += 1) {
        const values = samples.map((sample) => sample[series]).filter(Number.isFinite);
        if (values.length < 2) {
          continue;
        }
        let minimum = Math.min(...values);
        let maximum = Math.max(...values);
        if (minimum === maximum) {
          minimum -= 1;
          maximum += 1;
        }
        context.strokeStyle = palette[series % palette.length];
        context.lineWidth = 1.8;
        context.beginPath();
        let started = false;
        samples.forEach((sample, index) => {
          const value = sample[series];
          if (!Number.isFinite(value)) {
            started = false;
            return;
          }
          const x = 42 + (width - 50) * index / Math.max(1, samples.length - 1);
          const y = 12 + (height - 32) * (maximum - value) / (maximum - minimum);
          if (started) {
            context.lineTo(x, y);
          } else {
            context.moveTo(x, y);
            started = true;
          }
        });
        context.stroke();
      }
    }

    document.getElementById("refresh").addEventListener("click", () => {
      vscode.postMessage({ type: "refresh" });
    });
    document.getElementById("connect").addEventListener("click", () => {
      vscode.postMessage({
        type: "connect",
        candidate: portSelect.value,
        baud: baudInput.value
      });
    });
    document.getElementById("disconnect").addEventListener("click", () => {
      vscode.postMessage({ type: "disconnect" });
    });
    document.getElementById("gains").addEventListener("submit", (event) => {
      event.preventDefault();
      const gains = {};
      for (const name of gainNames) {
        const input = document.getElementById(name);
        const value = Number(input.value);
        if (input.value.trim() === "" || !Number.isFinite(value)) {
          message.textContent = "Enter finite values for every gain.";
          return;
        }
        gains[name] = value;
      }
      if (motorIdInput.value.trim() === "") {
        message.textContent = "Enter a motor ID or receive one from a sample.";
        return;
      }
      vscode.postMessage({
        type: "sendGains",
        motorId: motorIdInput.value,
        gains
      });
    });
    window.addEventListener("resize", drawGraph);
    window.addEventListener("message", (event) => {
      const data = event.data;
      if (data.type === "ports") {
        const previous = portSelect.value;
        portSelect.replaceChildren();
        for (const candidate of data.ports) {
          const option = document.createElement("option");
          option.value = candidate;
          option.textContent = candidate;
          portSelect.appendChild(option);
        }
        if (previous && data.ports.includes(previous)) {
          portSelect.value = previous;
        }
        if (!data.ports.length) {
          const option = document.createElement("option");
          option.textContent = "No candidate ports found";
          option.value = "";
          portSelect.appendChild(option);
        }
      } else if (data.type === "connection") {
        status.textContent = data.connected
          ? "Connected to " + data.candidate + " at " + data.baudRate + " baud; identity unverified."
          : "Disconnected.";
      } else if (data.type === "sample") {
        samples.push(data.values.slice(1, ${firstGainField}));
        if (samples.length > ${liveSampleLimit}) {
          samples.shift();
        }
        motorIdInput.value = String(data.values[${motorIdField}]);
        gainNames.forEach((name, index) => {
          document.getElementById(name).value = String(
            data.values[${firstGainField} + index] / ${gainScale}
          );
        });
        message.textContent = "Latest D1,S: " + data.values.join(", ");
        drawGraph();
      } else if (data.type === "sent") {
        message.textContent = "D1,G gains sent.";
      } else if (data.type === "error") {
        message.textContent = data.message;
      }
    });
    vscode.postMessage({ type: "ready" });
    drawGraph();
  `;
  return `<!DOCTYPE html>
    <html lang="en">
    <head>
      <meta charset="UTF-8">
      <meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'nonce-${nonce}'; script-src 'nonce-${nonce}';">
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
      <title>DOONOS Live PID/FF Tuning</title>
      <style nonce="${nonce}">
        body { color: var(--vscode-foreground); background: var(--vscode-editor-background); font-family: var(--vscode-font-family); padding: 14px; }
        h2 { margin-top: 0; }
        .notice { color: var(--vscode-descriptionForeground); margin: 6px 0 14px; }
        .row { display: flex; flex-wrap: wrap; align-items: end; gap: 8px; }
        label { display: block; font-size: 12px; margin-bottom: 4px; }
        select, input, button { color: var(--vscode-input-foreground); background: var(--vscode-input-background); border: 1px solid var(--vscode-input-border, var(--vscode-panel-border)); padding: 6px; }
        select { min-width: 250px; }
        button { cursor: pointer; }
        #status, #message { min-height: 1.4em; margin: 10px 0; }
        canvas { width: 100%; height: 300px; display: block; border: 1px solid var(--vscode-panel-border); }
        fieldset { border: 1px solid var(--vscode-panel-border); margin: 14px 0; padding: 10px; }
        .gains { display: grid; grid-template-columns: repeat(auto-fit, minmax(100px, 1fr)); gap: 8px; }
        .gains input { box-sizing: border-box; width: 100%; }
      </style>
    </head>
    <body>
      <h2>Live PID/FF Tuning</h2>
      <p class="notice">Candidate ports are unverified. The chart plots numeric fields from incoming D1,S lines; no device identity or serial ABI is assumed.</p>
      <div class="row">
        <div><label for="port">Serial candidate</label><select id="port"></select></div>
        <div><label for="baud">Baud rate</label><input id="baud" type="number" min="1" step="1" required placeholder="Enter baud rate"></div>
        <button id="refresh" type="button">Refresh ports</button>
        <button id="connect" type="button">Connect</button>
        <button id="disconnect" type="button">Disconnect</button>
      </div>
      <div id="status">Disconnected.</div>
      <canvas id="graph" aria-label="Live D1,S sample graph"></canvas>
      <p class="notice">Telemetry fields are graphed by field order; each valid sample updates motor ID and the eight gains.</p>
      <div><label for="motorId">Motor ID</label><input id="motorId" type="number" step="1" placeholder="Populated by D1,S sample"></div>
      <form id="gains">
        <fieldset>
          <legend>PID and feedforward gains</legend>
          <div class="gains">
            ${gainNames
              .map(
                (name) =>
                  `<div><label for="${name}">${name}</label><input id="${name}" type="number" step="any" min="-2147.483648" max="2147.483647" placeholder="from sample"></div>`,
              )
              .join("")}
          </div>
        </fieldset>
        <button type="submit">Send D1,G gains</button>
      </form>
      <div id="message" role="status" aria-live="polite"></div>
      <script nonce="${nonce}">${script}</script>
    </body>
    </html>`;
}

function errorText(error: unknown): string {
  return error instanceof Error ? error.message : String(error);
}
