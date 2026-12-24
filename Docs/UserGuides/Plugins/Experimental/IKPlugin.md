# IKPlugin

> **Tier:** Experimental | **Status:** `Experimental - Active` | **Path:** `Plugins/Experimental/IKPlugin/`

2D and 3D Inverse Kinematics solvers (Two-Bone, FABRIK, CCD), aim constraints, foot grounding, gameplay function library, and MCP tools.

---

## For Designers

- **Scene Setup:**
  - Attach `IKChain2DComponent` to a rigged entity's chain root and `IKTarget2DComponent` to target/effector entities.
  - Select solver type (`IKSolverType`: Two-Bone, FABRIK, CCD) and tune iteration limits/tolerances in the Inspector.
- **Settings:** Configure global solver defaults in **Project Settings -> IK** (`IKProjectSettings`).

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `IIKSolver` (`Solvers/IIKSolver.hpp`) | Base solver interface & `IKSolverType` enum |
| `TwoBoneIKSolver2D` / `TwoBoneIKSolver3D` | Analytical 2-bone limb solvers |
| `FABRIKSolver2D` / `FABRIKSolver3D` | Forward And Backward Reaching IK for multi-bone chains |
| `CCDIKSolver2D` / `CCDIKSolver3D` | Cyclic Coordinate Descent iterative solvers |
| `AimConstraint2D` / `AimConstraint3D` | Look-at / aim constraints |
| `FootGrounder2D` / `FootGrounder` | Terrain raycast foot-placement helpers |
| `IKChain2DComponent` & `IKTarget2DComponent` | ECS `TComponent`s |
| `IKGameplayLib` & `IKMCPTools` | `TFunctionLibrary` gameplay API & MCP automation tools |
