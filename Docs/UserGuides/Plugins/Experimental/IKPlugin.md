# IKPlugin User Guide

**Location:** `Plugins/Experimental/IKPlugin/`  
**Category:** Experimental Plugin (2D & 3D Inverse Kinematics)  
**Status:** Active (multiple 2D/3D solvers, components, project settings, and gameplay helpers)

---

## 1. Plain-English Overview

**IKPlugin** lets character limbs **automatically reach targets** (like a foot planting on uneven ground or a hand aiming at a lever) instead of animating every possible angle by hand.

- **When to use it:** For procedural foot grounding, aiming heads/arms toward the cursor, or reaching/grabbing animations.
- **Key parts in `src/`:** `IKChain2DComponent`, `IKTargetComponent`, `IKProjectSettings`, `IKGameplayLib`, and solvers under `Solvers/`.

---

## 2. Settings & Modes Permutation Matrix

### A. Available Solvers (`Solvers/`)
| If you want... | Use this Solver |
|---|---|
| **Standard 2-bone arm or leg (2D / 3D)** | `TwoBoneIKSolver2D` / `TwoBoneIKSolver3D` |
| **Multi-bone flexible chain (2D / 3D)** | `FABRIKSolver2D` / `FABRIKSolver3D` |
| **Iterative angle-constrained chain (2D / 3D)** | `CCDIKSolver2D` / `CCDIKSolver3D` |
| **Head / turret look-at (2D / 3D)** | `AimConstraint2D` / `AimConstraint3D` |
| **Plant feet on slopes/terrain (2D / 3D)** | `FootGrounder2D` / `FootGrounder` |

### B. `IKChain2DComponent` Properties
| Property | Default | Purpose |
|---|---|---|
| `Enabled` | `true` | Turns the IK solve on/off |
| `Weight` | `1.0f` | Blends between original pose (`0.0`) and IK (`1.0`) |
| `RootBoneName` | `"thigh_r"` | Start bone of the chain |
| `MidBoneName` | `"calf_r"` | Middle hinge bone |
| `TipBoneName` | `"foot_r"` | End effector bone reaching the target |
| `BendPositive` | `true` | Chooses which direction the knee/elbow bends |

---

## 3. Step-by-Step Recipes

### Recipe A: Set Up a 2D Leg IK Chain
1. Enable `IKPlugin`.
2. Add `IKChain2DComponent` to your skeletal character entity.
3. Set `RootBoneName = "thigh_r"`, `MidBoneName = "calf_r"`, `TipBoneName = "foot_r"`.
4. Add an `IKTargetComponent` on your target entity and update the target position each frame.
5. Flip `BendPositive` if the knee bends backward.

---

## 4. Common Mistakes & Troubleshooting

- **Knee/elbow bends the wrong way:** Toggle `BendPositive` (`true` <-> `false`).
- **IK has no effect:** Verify `Enabled = true`, `Weight > 0.0`, and that all three bone names match the skeleton **exact case**.
