# OksaSDR in the Microsoft Store

The store listing's texts (en-US) and the answers Partner Center asks for,
kept here so every release uses the same ones (roadmap 526). A free app of
Oksa Consulting Oy's company account; Store ID `9N8DQQSZ952B`, page
<https://apps.microsoft.com/detail/9N8DQQSZ952B>.

| File | Partner Center field | Limit |
|---|---|---|
| `en-US/description.txt` | Description (plain text, no addresses) | 10,000 |
| `en-US/short_description.txt` | Short description | 270 best, 1,000 at most |
| `en-US/features.txt` | Product features, one a line | 20 of 200 |
| `en-US/search_terms.txt` | Search terms, one a line; no other products' names | 7 |
| `en-US/copyright.txt` | Copyright and trademark info | 255 |
| `en-US/licence_terms.txt` | Additional license terms | |
| `en-US/system_requirements.txt` | Additional system requirements | 11 of 200 each |
| `en-US/runfulltrust_reason.txt` | Submission options, restricted capability `runFullTrust` | |
| `en-US/certification_notes.txt` | Notes for certification | |

*What's new in this version* (1,500) stays empty at the first submission;
later it is the Windows part of the release's notes.

Pictures: PNG, 1366 x 768 or larger (1920 x 1080), at least four, up to ten, with
nothing private in them, no logos or texts added.

## The package

`mobile/windows/store` has the manifest, the identity, the icons and
`make-msix.ps1`; `mobile-windows.yml` makes the package from the zip's folder
in every run, as the artifact `OksaSDR-windows-...-x64-msix`. Unsigned: the
Store signs it. The version is the app's one number: 1.1 (283) is 1.1.283.0, and
each package in the Store needs a higher one than the one before.

To try one by hand, sign it with a certificate of your own whose subject is
the manifest's Publisher (`make-msix.ps1 -Test` makes a package with a test
identity beside the Store's copy), and trust that certificate on the test
computer only.

What the package does in the place of the program itself:

| Part | From the zip | From the Store |
|---|---|---|
| New versions | asks GitHub once a day | the Store updates it; *Check now* opens the Store's page |
| `oksasdr://` links | the program writes them into the registry | the manifest |
| The alert watch at the sign-in | a Run entry in the registry | the manifest's startup task, off until *Also when closed* is chosen |
| The firewall | Windows asks at the first start | the manifest's rule: incoming UDP |
| Removing | delete the folder | Windows' own *Uninstall* |

## Properties

| Field | Answer |
|---|---|
| Category | Utilities + tools |
| Privacy policy | Yes, it handles personal information (the callsign, sign-ins to the user's own services): `mobile/PRIVACY.md` on GitHub |
| Website | <https://oksasdr.com> |
| Support contact | <https://oksasdr.com/support> |
| Non-Microsoft drivers or NT services | No |

## Age ratings

The questionnaire's answers are Google Play's (`mobile/playstore/README.md`):
a utility or communication app; no violence, fear, sexuality, language, drugs,
gambling or purchases; the users can talk and write to each other (amateur
radio: voice, JS8, spots): yes; the exact position is not shared with other
users.
