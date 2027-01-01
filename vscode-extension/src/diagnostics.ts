import * as path from "node:path";

export type CompilerDiagnosticSeverity = "error" | "warning" | "information";

export interface CompilerDiagnostic {
  file: string;
  line: number;
  column: number;
  message: string;
  severity: CompilerDiagnosticSeverity;
}

export function parseCompilerDiagnostics(
  root: string,
  text: string,
): CompilerDiagnostic[] {
  const diagnostics: CompilerDiagnostic[] = [];
  const expression =
    /^(.*?):(\d+):(\d+):\s*(fatal error|error|warning|note):\s*(.*)$/gm;
  for (const match of text.matchAll(expression)) {
    diagnostics.push({
      file: path.resolve(root, match[1]),
      line: Math.max(0, Number(match[2]) - 1),
      column: Math.max(0, Number(match[3]) - 1),
      message: match[5],
      severity:
        match[4] === "error" || match[4] === "fatal error"
          ? "error"
          : match[4] === "warning"
            ? "warning"
            : "information",
    });
  }
  return diagnostics;
}
