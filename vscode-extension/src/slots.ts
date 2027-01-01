import * as vscode from "vscode";
import {
  maximumProgramSlot,
  minimumProgramSlot,
  programSlots,
  selectedProgramSlotKey,
} from "./config";

export async function chooseSlot(
  context: vscode.ExtensionContext,
  statusBar?: vscode.StatusBarItem,
): Promise<number | undefined> {
  const selected = await vscode.window.showQuickPick(
    programSlots.map((slot) => ({
      label: `Slot ${slot}`,
      description:
        slot === context.workspaceState.get(selectedProgramSlotKey)
          ? "selected"
          : "",
      slot,
    })),
    {
      placeHolder: `Choose a Brain program slot (${minimumProgramSlot}–${maximumProgramSlot})`,
    },
  );
  if (!selected) {
    return undefined;
  }
  await context.workspaceState.update(selectedProgramSlotKey, selected.slot);
  if (statusBar) {
    updateSlotStatus(statusBar, selected.slot);
  }
  return selected.slot;
}

export function updateSlotStatus(
  statusBar: vscode.StatusBarItem,
  selected: unknown,
): void {
  const slot =
    typeof selected === "number" && programSlots.includes(selected)
      ? selected
      : undefined;
  statusBar.text = `$(symbol-number) Slot ${slot ?? "—"}`;
  statusBar.tooltip = slot
    ? `DOONOS program slot ${slot}; click to change`
    : "Choose a DOONOS program slot";
  statusBar.show();
}
