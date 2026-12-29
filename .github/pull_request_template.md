## Change

<!-- What changes for the reader? What stays out of scope? Link any earlier or intermediate PRs. -->

## Verification

<!-- Before requesting review, use an isolated branch for remote validation. Never build or test on the shared Mac. For a bug, show the failing behavior before the fix and the passing result after it. Exercise the actual caller, not just a helper. -->

- Head and base SHAs:
- Reproduction and regression test, before and after:
- Branch CI and PR CI on Linux, macOS, Windows, and Windows native (links):
- VM: Blood version, `blood check`, `blood test`, counts, and affected build or smoke test:
- Not tested, with reason:

## Review

<!-- Read summaries, COMMENTED reviews, general comments and inline threads, including resolved ones and those on predecessor PRs. A green Greptile check means the review ran. It does not mean there were no findings. -->

- Greptile and Capy: link each finding to its fix and test, or give evidence that it does not apply. Record missing reviews explicitly.
- Independent QA: reviewer, exact SHA, scenarios checked, and verdict:

<!-- Maintainer: keep tsurupdf/verified pending until the evidence above is complete. Resolve threads only after independent verification. If a finding arrives later, invalidate the status and repeat review. After a fix or base update, repeat CI, VM, and independent QA on the new head. -->
<!-- Before merging, recheck the head, current main, checks, and all feedback. Set the tsurupdf/verified commit status to success only for that exact head and link this evidence. Squash with the expected head SHA. Check main CI before the next merge. Stop the queue on failure. -->
