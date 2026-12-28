# Third-Party Notices

Copyright (C) 2026 Arnab Das.

Moodboost is distributed under the GNU General Public License v3.0 or later (`GPL-3.0-or-later`). It links, embeds, or fetches the following components:

- **Qt 6.12.0** (`Core`, `Gui`, `Svg`, `Network`, `Multimedia`, `Concurrent`, `LinguistTools`, `Qml`, `Quick`, `QuickControls2`, `QuickLayouts`, `QuickDialogs2`, `Test`, `LabsPlatform`) - LGPL-3.0-only / GPL-3.0-only (The Qt Company Ltd.)
- **FFmpeg** via the Qt Multimedia FFmpeg backend - LGPL-2.1-or-later
- **OpenSSL 3** (`libcrypto`) - Apache-2.0
- **cjose** (vendored static snapshot, MIT) - Copyright (c) 2014-2024 Cisco Systems, Inc. and cjose contributors. See `third_party/cjose/LICENSE`.
- **Jansson 2.14** (vendored static, MIT) - Copyright (c) 2009-2024 Petri Lehtinen and contributors. See `third_party/jansson/LICENSE`.
- **MNN 3.6.2** (fetched at configure time, linked statically, Apache-2.0) - Copyright 2017-2025 Alibaba Group Holding Ltd.
- **Inter** font - SIL Open Font License 1.1. See `resources/fonts/OFL-Inter.txt`.
- **Noto Sans Bengali** font - SIL Open Font License 1.1. See `resources/fonts/OFL-NotoSansBengali.txt`.
- **MNN-Pocket-0.3B-MNN** (optional runtime download from Hugging Face, never bundled) - Apache-2.0 (taobao-mnn).

## ChatGuard training data

The ChatGuard Stage 1 model (`moderation/assets/chatguard_stage1.bin`, also published at https://github.com/thisisarnabdas/chatguard) is trained on synthetic examples plus the following external corpora. All retained external datasets use **Creative Commons Attribution 4.0 International (CC BY 4.0)**: https://creativecommons.org/licenses/by/4.0/

The datasets were modified for training: text was normalized with ChatGuard's normalizer, filtered to the categories noted below, deduplicated, and combined with synthetic training data. No raw dataset text is redistributed in Moodboost.

### Banglish Hate Speech Dataset

- Title: Banglish (Bengali in English letter) Hate Speech Dataset
- Authors: Tahbib Manzoor, Monjurul Sharker Omi, Arpan Das Abir, Md. Wahidur Rahman Araf, Tanvir Ahmed Abir, Faisal Bin Ashraf
- Publisher: Mendeley Data, BRAC University, 2022
- DOI: https://doi.org/10.17632/58sff5bdxd.1
- License: CC BY 4.0
- Used subset: Banglish comments labeled Hate = Yes in the Sexual, Slang, Appearance, and Others categories; all Hate = No comments. Normalized and deduplicated.

### BanglaHarassNet

- Title: BanglaHarassNet: A Multi-Platform Annotated Dataset for Online Harassment and Cyberbullying Detection in Bangladeshi Social Media
- Authors: Md Mijanur Rahman, Md. Maruful Islam, Sonjoy Babu Sumon, Md. Amdadul Islam, Md. Rafi Hossain
- Publisher: Mendeley Data, Southeast University, 2026
- DOI: https://doi.org/10.17632/cw6jrvxmhf.1
- License: CC BY 4.0
- Used subset: Bangla, Romanized, and English text from the Cyberbullying, Hate Speech, Sexual Harassment, and Trolling sheets plus Neutral; normalized and deduplicated.

### ToxLex_bn

- Title: ToxLex_bn: A Curated Dataset of Bangla Toxic Language Derived from Facebook Comment
- Author: Mamun Or Rashid
- Publisher: Mendeley Data, Jahangirnagar University, 2022
- DOI: https://doi.org/10.17632/9pz8ssmc49.2
- License: CC BY 4.0
- Used subset: Base toxic bigrams from the Sexist & Patriarchic bully, Misogynist bully, Vulgar, incivility & sarcasm, Moral Policing & Swear, Racism on Body, Gender & Color, and Name Trolling categories; normalized and deduplicated.

## Reproducing the ChatGuard model

Training code and model releases live in https://github.com/thisisarnabdas/chatguard. The vendored copy under `moderation/` is kept in sync with that repository.

```sh
python moderation/python/prepare_external_datasets.py \
    --raw-dir ~/.cache/moodboost-chatguard \
    --output ~/.cache/moodboost-chatguard/external_corpus.jsonl

cp moderation/assets/chatguard_stage1.bin /tmp/chatguard_stage1.previous.bin

python moderation/python/distill_stage2_to_stage1.py \
    --lambda-soft 0 \
    --corpus resources/ai/chat_moderation.json \
    --external-corpus ~/.cache/moodboost-chatguard/external_corpus.jsonl \
    --extra-weight 4.2 \
    --out moderation/assets/chatguard_stage1.bin \
    --shipped /tmp/chatguard_stage1.previous.bin \
    --tests-dir moderation/tests \
    --workdir /tmp/chatguard_distill_work

python moderation/python/export_golden_tests.py
```

Python requirements for dataset preparation and training are listed in `moderation/python/requirements.txt`.
