# AI Agents Maintenance

Schedule AI assistants to look for site cleanup tasks, such as missing image
alt text. Review their proposals in a queue before applying approved changes.

Scheduled agents or assistants can use the `maintenance_propose_change` tool
to queue general maintenance work. An administrator decides which queued
changes to apply. A dedicated audit agent can instead stage a forward draft
for review in AI Content Audit.

## Requirements

- PHP 8.2 or later
- `ai_agents` module
- `ai_assistants` module (for scheduled assistant runs)
- `ai_tools` module (for the proposal tools)

## Installation

- Install this module using the official
  [Backdrop CMS instructions](https://backdropcms.org/user-guide/modules).

## Configuration

1. Enable the module.
2. Go to **Administration > Configuration > AI > AI Agents > AI Maintenance**.
3. Select an active service account. Add an agent or assistant under
   **Scheduled jobs** and set its trigger prompt. Enable cron to run it
   periodically, or use **Run scheduled jobs now** on the dashboard.
4. On each backing agent used by a scheduled assistant
   (**admin/config/ai/ai-agents**), enable the `maintenance_propose_change`
   and `maintenance_list_proposals` tools so the agent can queue proposals.
5. Review queued items on the **Queue** tab, approve or reject them, and apply
   approved changes (cron also applies a batch of approved items per run).

## Suggest edits from AI Content Audit

1. Enable [AI Content Audit](https://github.com/backdrop-contrib/ai_content_audit)
   and [Draft Workflow](https://github.com/backdrop-contrib/draft_workflow).
   Enable draft revisions for the content types the agent will work on.
2. In AI Agents, create a dedicated agent with a tool-capable model and
   enable `audit_list_findings`, `audit_get_node_content`, and
   `audit_propose_edit`. These are the only tools this job needs.
3. Give the service account `propose ai content audit drafts`, content access,
   permission to edit the target content, and `create draft revisions`.
   Give human reviewers the separate Audit and Draft Workflow permissions
   needed to review and publish changes.
4. Add the agent under **Scheduled jobs**. Start with a prompt such as
   “List up to three findings with the refresh recommendation. Read each
   current revision before proposing an edit. Draft only changes supported
   by the evidence. Skip pages where draft creation is unavailable or where
   you need someone to verify a fact.”
5. Complete a Content Audit scan, then run the scheduled job. Open the
   **AI Content Audit action queue** to review its proposals. Use Draft
   Workflow's revision editor to make manual changes. The public version
   stays as-is until a reviewer activates a revision.

## Documentation

Find setup, examples, and troubleshooting in the [project wiki](https://github.com/backdrop-contrib/ai_agents_maintenance/wiki).

## AI Agent Tools

| Tool | Purpose |
|---|---|
| `maintenance_propose_change` | Queue a proposal for human review. Built-in task types: `file_alt_from_usage`, `recommendation`, `node_publish_status`, `node_field_update`, and `taxonomy_term_assign`. Does not pause agent runs for live approval — the queue serves as the human-in-the-loop approval gate. |
| `maintenance_list_proposals` | List queued proposals (filterable by status: `pending`, `approved`, `applied`, `rejected`, `failed`) to avoid duplicates and report queue state back to agents. |

## Pluggable Task Handlers API

Other modules (such as `ai_content_audit`, `ai_seo_advisor`, or custom site features) can register custom maintenance task types using `hook_ai_agents_maintenance_task_info()`:

```php
/**
 * Implements hook_ai_agents_maintenance_task_info().
 */
function mymodule_ai_agents_maintenance_task_info() {
  return [
    'custom_cleanup_task' => [
      'label' => t('Custom Cleanup Task'),
      'description' => t('Executes automated site hygiene upon admin approval.'),
      'entity_type' => 'node',
      'has_automatic_apply' => TRUE,
      'apply_callback' => 'mymodule_apply_cleanup_task',
    ],
  ];
}

/**
 * Task execution callback.
 */
function mymodule_apply_cleanup_task(array &$item, &$error = '') {
  // Apply changes safely with optimistic concurrency checks.
  // Return TRUE on success, or set $error and return FALSE.
  return TRUE;
}
```

Registered task types are automatically added to the `maintenance_propose_change` tool's schema and displayed in the administrative task matrix at **Admin > Configuration > AI > AI Agents > AI Maintenance > Settings**.

## Security & Service Accounts

Scheduled jobs run as the configured service account. Jobs skip execution and
log a warning when the account is missing, inactive, or set to User 1. Create
a dedicated account with only the permissions its enabled tools require.
General maintenance proposal tools require `administer ai maintenance`. For
audit suggestions, use the narrower permissions above.

## Automated Testing

To run the isolated scheduled-audit workflow test, enable Testing and run
**AI Agents Maintenance → Scheduled audit draft proposals**. This test uses
a deterministic provider and requires AI Content Audit and Draft Workflow.

An additional maintenance queue check can run from the Backdrop root on a
disposable test site:

```bash
php modules/contrib/ai_agents_maintenance/tests/test_maintenance.php
```

## Issues

Bugs and feature requests should be reported in the
[Issue Queue](https://github.com/backdrop-contrib/ai_agents_maintenance/issues).

## Current Maintainer

[Justin Keiser](https://github.com/keiserjb)

## Credits

- Created for Backdrop CMS by [Justin Keiser](https://github.com/keiserjb).
- Developed with AI assistance.

## License

This project is GPL v2 software. See the LICENSE.txt file in this directory
for complete text.
