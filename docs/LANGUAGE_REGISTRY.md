# Speech language and voice registry

`config/speech_languages.json` is the bounded language registry (`cineforge.language-registry.v1`) used by `scripts/synthesize-dialogue.py`. It lists language codes, names, statuses (`supported`, `translation_required`, `feasibility_review_required`) and notes. Unknown schemas/fields and malformed entries reject. The script validates `--language` against the registry before synthesis; unknown languages and gated languages fail before any provider call.

## Current entries
- `en` — supported reference language; provider voice/model availability must still be verified locally.
- `es`, `fr` — translations must be supplied in dialogue JSON; provider voice support must be verified locally.
- `hmn` — **feasibility review required**. No validated Piper or OpenAI Hmong voice/model, installed local model, or native-speaker quality review is recorded in this repository. The Hmong example text in documentation does not establish speech support. The CLI rejects `hmn` unless `--allow-unverified-language` is explicitly passed after manual review.

## Hmong feasibility review status
Required before changing `hmn` to supported:
1. Install/verify a permitted Piper Hmong model or an authorized provider voice and record its license/provenance.
2. Check writing-system coverage and pronunciation with a native speaker or qualified reviewer.
3. Add matching `styles`/`actors` routes for the chosen provider/language and verify scheduled durations.
4. Record real-provider output, limitations and approval in `docs/EXPERIMENTS.md`.

Until then, Hmong support remains unverified and the registry gate is intentional; it is not a blocker to local non-Hmong development.
