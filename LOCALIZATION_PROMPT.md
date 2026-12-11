**Language menu location:** [Describe where the menu should appear.]

# Implement runtime localization in this project

Inspect the current project and implement localization in the application itself. The user's only required input is the location of the language menu. If the location appears above or in the user's message, start immediately. Otherwise, ask only: “Where should the language menu appear?” Determine the framework, file paths, settings mechanism, and build commands from the project.

## 1. Follow the project's structure

Identify the application entry point, UI, shared components, bundled resources, settings, build process, and any existing localization system. Do not assume a framework, directory layout, or settings screen. If localization already exists, integrate the language files described below with it so there is one source of translations and one active language. In a repository with multiple applications, use the requested menu location to identify the target. If the project has no UI, report that limitation instead of creating an artificial interface.

## 2. Preserve the language file format

Place a `lang` directory in the application's resource tree and bundle these four files:

| Resource | Language | Direction |
| --- | --- | --- |
| `lang/US-En.lang` | English (default) | Left to right |
| `lang/IR-Fa.lang` | Persian | Right to left |
| `lang/SA-Ar.lang` | Arabic | Right to left |
| `lang/CN-Zh.lang` | Simplified Chinese | Left to right |

Each file must contain valid UTF-8 JSON and use the literal `.lang` extension. Preserve the country–language order and exact casing. If the framework requires a locale identifier such as `fa-IR`, map it internally. The released application must be able to load the files without a development-machine path or an online translation service.

Use the English file as the structural template. All locales must have the same recursive keys, nesting, value types, and array lengths. Each option must retain its meaning at the same array index. Translate only text values. Group stable keys by feature and meaning, such as `language.label` or `messages.send`; include only features the application has. For dynamic text, translate complete sentences using numbered placeholders such as `{0}` and `{1}`. Translations may reorder placeholders but must preserve each index and its number of occurrences.

## 3. Translate user-visible text

Audit every UI path, including secondary screens, forms, menus, help text, accessibility labels, notifications, errors, and messages produced outside the UI layer but displayed to users. Load the default English copy from its language file too. Provide complete translations that fit the context in all four languages.

Preserve user input, conversation content, filenames, identifiers, stored values, error codes, protocol values, and internal logs. For selectable options, translate only the displayed labels: switching languages must preserve the selected value and its behavior.

## 4. Switch language and direction at runtime

Use the framework's own mechanisms to expose the active language, available languages, layout direction, and translations throughout the application. Support dot-separated key lookup, lists of labels, structured values, and numbered placeholder substitution. For a missing or invalid value, try English first, then use a safe fallback.

Load and validate a locale before activating it. Update translations, language, and direction together. If loading fails, retain the current language, menu selection, and saved preference. After a successful switch, refresh visible text and models immediately while preserving the current screen, form input, and selections. No restart should be necessary.

Apply direction at the UI root. Mirror directional layouts and alignment in Persian and Arabic; restore left-to-right layout in English and Simplified Chinese. Inspect overlays, directional icons, spacing, and manually positioned elements. Avoid mirroring elements twice. Preserve data order, the meaning of fixed axes, and the readability of identifiers.

## 5. Place the menu and remember the selection

Place the language menu exactly where the user requested. Match the surrounding controls in appearance and interaction. Display only locale codes, such as `IR-Fa`, without extensions. The selected item must always reflect the language actually in use. Prefer opening upward; if space is limited or a native control chooses the direction, keep every option accessible. Align the menu with its trigger in both layout directions.

Save a language only after successful activation. Use the project's existing settings mechanism and preserve unrelated preferences. If none exists, use the platform's conventional settings store. Restore the selection on startup. If the saved code is absent or unsupported, or its file is invalid, start with `US-En`.

## 6. Verify and report

- Validate UTF-8 JSON, matching structures, array lengths, and placeholder indices and counts across all four files.
- Run the relevant build and project checks. Verify that the packaged application includes the language resources.
- Where the environment permits, switch through all four languages using the actual menu. Check immediate text and direction changes, menu placement and alignment, and preservation of input and selections.
- Restart to verify persistence. Check startup fallback for missing or invalid preferences and verify that a failed switch leaves the current language intact.
- Search the source for remaining hardcoded user-visible text and review matches in context.

In the final report, give the menu location, actual resource paths, settings mechanism, files changed, and results of the checks performed. Identify any check you could not run and explain why. Describe exactly which files or resource registrations must change to add another language. Keep the implementation focused on localization.
