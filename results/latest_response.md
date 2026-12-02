# GitHub push and GPU workstation status

- The local repository is `master`, with `origin` set to `https://github.com/nghiant2921-creator/homed.git`.
- Verified GitHub `refs/heads/master` is at commit `832f04f1d96431d57535c25718357607a6383305`, matching the latest local commit at verification time. The project is pushed; no additional push command is needed unless new commits are made.
- To push future changes from the project directory:

  ```bash
  git add .
  git commit -m "Describe your change"
  git push
  ```

- `.env`, Python environments, `node_modules`, dataset archives/extracted images, weights, and training runs are ignored by Git. Never commit the Gemini API key.
- Dataset archives are several gigabytes and are not included. Obtain the data separately from its original source, respecting its license and the attribution in `TCM-Tongue/README.md`.
- The current local model is a CPU smoke-test checkpoint (`torch 2.15.0+cpu`, `CUDA=False`), not a full GPU-trained model. Training uses the 20 classes in `tcm_tongue.yaml`. On an NVIDIA workstation, install a CUDA-compatible PyTorch build, verify `torch.cuda.is_available()` is `True`, install `requirements-training.txt`, put the dataset in the documented directory, then run `python TCM-Tongue/dataset/train.py`.

## Edge Triage C daemon

- The C source now supports native Windows testing and Ubuntu POSIX.
- Native Windows uses UDP loopback (`127.0.0.1:9001`) and UDP alerts (`127.0.0.1:9002`); `--fifo` remains POSIX-only.
- Verified native build and 12-frame inference smoke test with MSYS2/UCRT64 GCC and Winsock 2. The executable starts, warms up after 10 frames, emits `status:"OK"` JSON, and writes a 56-byte baseline profile atomically.
- Ubuntu 24.04 build:

  ```bash
  gcc -std=c11 -O2 -Wall -Wextra src/CCplusCsharp/edge_triage_daemon.c -lm -o edge_triage_daemon
  ```

- Run in WSL with UDS defaults or explicit `--uds`, `--fifo`, `--alert-uds`, `--profile`, `--subject-id`, `--init-hr`, and `--init-spo2` options.
- Gemini API and fall-detection model weights are not required to build or run this C daemon.

## Python baseline inspection on Windows

- The Code Runner log calls `python -u`; PowerShell resolves `python` to the WindowsApps stub, while the Python 3.11 launcher and project `.venv` are installed.
- `src/python/inspect_baseline.py` now accepts an optional profile path and defaults to `C:\Temp\patient_baseline.bin` on Windows (`/tmp/patient_baseline.bin` on Linux).
- Verified with `py -3.11 src\python\inspect_baseline.py` and the workspace venv; it reads the 56-byte profile and validates its CRC.

## GDB output: edge_vital_triage

- The debugger launched `src/CCplusCsharp/edge_vital_triage.exe`, built from `edge_vital_triage.c`, not the persistent `edge_triage_daemon.c`.
- In `edge_vital_triage.c`, `main(void)` simulates 20 telemetry frames, emits predictions after the 10-frame buffer fills (ticks 9-19), then returns 0. GDB's "exited normally" is expected, not a crash.
- Ran the debugger-targeted executable directly: it printed 11 JSON prediction lines and exited with code 0.
- To run a persistent sensor daemon, build and launch `edge_triage_daemon.c` / `edge_triage_daemon.exe` instead; it waits for input until Ctrl+C.
- TCM training remains CPU smoke-test configuration when CUDA is unavailable, with 20 configured classes and no training-run checkpoint found. The fall-detection folder has no model/README in this workspace. The Gemini key variable exists in `.env`, but its value is not needed for this C test.

## Git command typo

- The PowerShell command `gid add .` failed because `gid` is not a command; the Git command is `git add .`.
- `.env` is ignored by Git. `git status --short` shows multiple untracked paths, so review them before staging everything. No files were staged automatically.

## Current workspace and frontend check (2026-11-26)

- The browser's `ERR_CONNECTION_REFUSED` was caused by no process listening on `127.0.0.1:5173`. Started the existing Vite dev command (`npm run dev`); Vite 8.3.8 is now listening at `http://127.0.0.1:5173/`.
- Verified `/`, `/src/main.jsx`, and `/src/App.jsx` return HTTP 200. The dev server is still running in this session. If it stops, restart it from the repository root with `npm run dev`.
- Frontend dependencies are installed; Node.js is `v26.8.2` and npm is `11.19.1`. Vite proxies `/api` to `http://localhost:3000` unless `VITE_BACKEND_URL` is configured. The Express backend is separate from the frontend dev server.
- `.env` contains a `GEMINI_API_KEY` variable; its value was not read or recorded. Existing Express endpoints are `/api/analyze/tongue`, `/api/analyze/fall`, and `/api/analyze/holistic`.
- TCM-Tongue has 20 configured classes. Latest checkpoint is `TCM-Tongue/dataset/TCM_Tongue_Runs/yolo11_tcm-5/weights/best.pt` (with matching `last.pt`). Its training args show `yolo11n.pt`, 1 epoch, 5% of data, 320px images, batch 4, and 0 workers. Runtime reports `torch 2.15.0+cpu` and `CUDA=False`; this is a CPU smoke-test checkpoint, not a full GPU training result.
- `fall-detection-system/` includes its README, inference/training-related scripts, and `yolo11n-pose.pt`; no custom fall-model checkpoint was present. The benchmark file reports 7.6 PyTorch FPS versus 2.3 ONNX FPS. Do not treat the base pose weights or this benchmark as evidence of a separately trained fall classifier.
- Before this integration, the Vital Signs dashboard used demo records or locally imported JSONL only. The daemon emits fields including `tick`, `hr`, `spo2`, `torso_deg`, `prediction`, and `confidence`; it may first emit `WARMING_UP`. Vital Signs has fixed C inference weights, with no training script or labelled dataset.
- Vital Signs integration now uses the chosen latest-record flow: import daemon JSONL, then submit only the most recent valid reading to `/api/analyze/holistic`. The endpoint accepts a vital-signs-only request or combines it with tongue/fall media, validates malformed/warming-up records, and includes a dedicated vital-signs explanation in the response. The dashboard renders the result in labelled sections.
- Local verification passed for valid, malformed, `WARMING_UP`, invalid-confidence, and empty requests; valid telemetry returned HTTP 200 without making a Gemini request. A separate attempt with the configured `.env` key was rejected by Gemini with `API_KEY_INVALID`; the key itself was not read or recorded. Replace it with a valid key before expecting Gemini interpretation.

## Publishing the dashboard to the Internet (2026-11-26)

- The repository has `.github/workflows/deploy-pages.yml`; its build step succeeds and builds with `/homed/` as the Vite base path.
- The public Pages URL `https://nghiant2921-creator.github.io/homed/` currently returns 404. The latest workflow's build job succeeded, but its deploy job failed with GitHub's message to enable Pages in repository settings.
- Enable it in GitHub repository **Settings → Pages → Build and deployment → Source: GitHub Actions**. Then push the desired commit to `master` or run the workflow manually from the Actions tab. Wait for both `build` and `deploy` jobs to succeed before opening the Pages URL.
- GitHub Pages only hosts the static demo. It does not host `server.js`, Python model inference, or Gemini requests. The Vite `/api` proxy is development-only; production API use requires a separately hosted HTTPS backend and frontend API-base configuration. Never expose `GEMINI_API_KEY` in browser code or send real patient data to the public demo.
- GitHub Packages is not part of this deployment. The GitHub Actions workflow builds and publishes `dist/` directly as a Pages artifact; no container/package image is required. Select **GitHub Actions** under repository **Settings → Pages**, not a package under **Packages**.
- In the Pages workflow-template screen, do not choose the suggested **GitHub Pages Jekyll** or **Static HTML** templates and do not create a duplicate workflow. The repository already has `.github/workflows/deploy-pages.yml`, which builds the Vite app with the correct `/homed/` base; enable the Pages GitHub Actions source, then rerun that existing workflow.
- Follow-up check at 16:03: the Pages URL still returns 404 and the repository still has only the original failed run (`45782044316`); its build job passed and deploy job failed because Pages was not enabled. No successful deployment has occurred yet.
- Manual rerun instructions: after setting Pages source to GitHub Actions, open `https://github.com/nghiant2921-creator/homed/actions/workflows/deploy-pages.yml`, click **Run workflow**, select `master`, and confirm **Run workflow**. The workflow defines `workflow_dispatch`, so no template workflow is needed. A manual run deploys only the code already pushed to GitHub; local uncommitted changes must first be committed and pushed.
- Deployment attempt 2 was blocked by the `github-pages` environment rule: branch `master` is not allowed. Fix under repository **Settings → Environments → github-pages → Deployment branches and tags** by adding an allow rule for `master`; then rerun the failed deployment job. Prefer allowing only `master` rather than removing all deployment restrictions.
