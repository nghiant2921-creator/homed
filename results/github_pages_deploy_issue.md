# GitHub Pages deployment blocked by branch protection

Checked on 2026-11-26.

- Workflow run: https://github.com/nghiant2921-creator/homed/actions/runs/45782044316
- Build and Pages artifact upload succeeded on `master`.
- The deploy job was rejected because the `github-pages` environment does not
  allow deployment from `master`.
- No workflow code change is needed for this error.

To allow the existing frontend deployment:

1. Open repository Settings → Environments → `github-pages`.
2. Under Deployment branches and tags, add the `master` branch. Prefer adding
   only `master` rather than allowing every branch.
3. Save the environment protection rules.
4. Open the failed Actions run and select Re-run jobs, or wait for the next
   frontend push to `master`.

The site remains a public, static demo and is not connected to the Ubuntu
backend. Do not publish patient data or backend secrets.
