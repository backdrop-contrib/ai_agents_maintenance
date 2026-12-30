<?php


/**
 * @file
 * Admin forms for AI Agent Maintenance.
 */

/**
 * Dashboard form.
 */
function ai_agents_maintenance_dashboard_form($form, &$form_state) {
  $counts = ai_agents_maintenance_queue_counts();
  $recent = ai_agents_maintenance_recent_items(10);

  $form['intro'] = [
    '#markup' => '<p>' . t('Run scheduled agents to create proposals. Review general maintenance proposals on the Queue tab.') . '</p>',
  ];

  if (module_exists('ai_content_audit') && user_access('administer ai content audit')) {
    $form['audit'] = [
      '#markup' => '<p>' . t('For audit findings and suggested revisions, open the <a href="@url">AI Content Audit action queue</a>.', ['@url' => url('admin/config/ai/content-audit/queue')]) . '</p>',
    ];
  }

  $form['counts'] = [
    '#theme' => 'table',
    '#header' => [t('Status'), t('Count')],
    '#rows' => [
      [t('Pending'), isset($counts['pending']) ? $counts['pending'] : 0],
      [t('Approved'), isset($counts['approved']) ? $counts['approved'] : 0],
      [t('Applied'), isset($counts['applied']) ? $counts['applied'] : 0],
      [t('Rejected'), isset($counts['rejected']) ? $counts['rejected'] : 0],
      [t('Failed'), isset($counts['failed']) ? $counts['failed'] : 0],
    ],
  ];

  $form['actions'] = ['#type' => 'actions'];
  $form['actions']['scan_now'] = [
    '#type' => 'submit',
    '#value' => t('Scan for missing image alt text'),
    '#op' => 'scan',
  ];
  $form['actions']['run_scheduled'] = [
    '#type' => 'submit',
    '#value' => t('Run scheduled jobs now'),
    '#op' => 'run_scheduled',
  ];
  $form['actions']['apply_now'] = [
    '#type' => 'submit',
    '#value' => t('Apply approved now'),
    '#op' => 'apply',
  ];

  $rows = [];
  foreach ($recent as $item) {
    $rows[] = [
      check_plain($item['status']),
      check_plain($item['task_type']),
      _ai_agents_maintenance_item_target_label($item),
      check_plain($item['after_value']),
      check_plain($item['reason']),
      format_date($item['created'], 'short'),
    ];
  }

  $form['recent'] = [
    '#theme' => 'table',
    '#header' => [t('Status'), t('Task'), t('Target'), t('Proposed change'), t('Reason'), t('Created')],
    '#rows' => $rows,
    '#empty' => t('No queued maintenance items yet.'),
  ];

  return $form;
}

/**
 * Dashboard submit.
 */
function ai_agents_maintenance_dashboard_form_submit($form, &$form_state) {
  $op = !empty($form_state['triggering_element']['#op']) ? $form_state['triggering_element']['#op'] : '';
  $config = config('ai_agents_maintenance.settings');
  $scan_limit = (int) ($config->get('scan_batch_size') ?: 10);
  $apply_limit = (int) ($config->get('apply_batch_size') ?: 10);

  if ($op === 'scan') {
    $result = ai_agents_maintenance_scan_alt_candidates($scan_limit);
    backdrop_set_message(t('Queued @queued candidate(s).', ['@queued' => !empty($result['queued']) ? $result['queued'] : 0]));
  }
  elseif ($op === 'run_scheduled') {
    $jobs = ai_agents_maintenance_run_scheduled_jobs();
    if (!empty($jobs['busy'])) {
      backdrop_set_message(t('Scheduled jobs are already running.'), 'warning');
    }
    else {
      backdrop_set_message(t('Completed @ran scheduled job(s). @failed failed. See the recent log messages for errors.', [
        '@ran' => $jobs['ran'],
        '@failed' => $jobs['failed'],
      ]), $jobs['failed'] ? 'warning' : 'status');
    }
  }
  elseif ($op === 'apply') {
    $applied = ai_agents_maintenance_apply_approved_items($apply_limit);
    backdrop_set_message(t('Applied @count approved item(s).', ['@count' => $applied]));
  }

  $form_state['redirect'] = 'admin/config/ai/ai-agents/maintenance';
}

/**
 * Queue review form.
 */
function ai_agents_maintenance_queue_form($form, &$form_state) {
  $filter = isset($_GET['status']) ? trim($_GET['status']) : 'active';
  $status_options = [
    'active' => t('Active (Pending & Approved)'),
    'all' => t('All statuses'),
    'pending' => t('Pending'),
    'approved' => t('Approved'),
    'applied' => t('Applied'),
    'rejected' => t('Rejected'),
    'failed' => t('Failed'),
  ];

  $form['filter'] = [
    '#type' => 'fieldset',
    '#title' => t('Filter queue'),
    '#collapsible' => TRUE,
    '#collapsed' => ($filter === 'active'),
  ];
  $form['filter']['status'] = [
    '#type' => 'select',
    '#title' => t('Status'),
    '#options' => $status_options,
    '#default_value' => $filter,
  ];
  $form['filter']['filter_submit'] = [
    '#type' => 'submit',
    '#value' => t('Filter'),
    '#op' => 'filter',
  ];

  $query_status = '';
  if ($filter === 'active') {
    $query_status = ['pending', 'approved'];
  }
  elseif ($filter !== 'all' && isset($status_options[$filter])) {
    $query_status = $filter;
  }

  $items = ai_agents_maintenance_get_queue_items(100, $query_status);
  $options = [];

  foreach ($items as $item) {
    $qid = (int) $item['qid'];
    $options[$qid] = [
      _ai_agents_maintenance_queue_status_label($item['status']),
      check_plain($item['task_type']),
      _ai_agents_maintenance_item_target_label($item),
      check_plain($item['before_value']),
      check_plain($item['after_value']),
      check_plain($item['reason']),
      format_date($item['created'], 'short'),
    ];
  }

  $form['queue'] = [
    '#type' => 'tableselect',
    '#header' => [t('Status'), t('Task'), t('Target'), t('Before'), t('After'), t('Reason'), t('Created')],
    '#options' => $options,
    '#empty' => t('No maintenance candidates queued matching criteria.'),
  ];

  $form['actions'] = ['#type' => 'actions'];
  $form['actions']['approve'] = [
    '#type' => 'submit',
    '#value' => t('Approve selected'),
    '#op' => 'approve',
  ];
  $form['actions']['approve_apply'] = [
    '#type' => 'submit',
    '#value' => t('Approve & apply immediately'),
    '#op' => 'approve_apply',
  ];
  $form['actions']['reject'] = [
    '#type' => 'submit',
    '#value' => t('Reject selected'),
    '#op' => 'reject',
  ];
  $form['actions']['apply'] = [
    '#type' => 'submit',
    '#value' => t('Apply selected approved'),
    '#op' => 'apply',
  ];

  return $form;
}

/**
 * Queue submit.
 */
function ai_agents_maintenance_queue_form_submit($form, &$form_state) {
  $op = !empty($form_state['triggering_element']['#op']) ? $form_state['triggering_element']['#op'] : '';

  if ($op === 'filter') {
    $status_val = $form_state['values']['status'];
    $form_state['redirect'] = [
      'admin/config/ai/ai-agents/maintenance/queue',
      ['query' => ['status' => $status_val]],
    ];
    return;
  }

  $selected = [];
  if (!empty($form_state['values']['queue']) && is_array($form_state['values']['queue'])) {
    foreach ($form_state['values']['queue'] as $qid => $checked) {
      if ($checked) {
        $selected[] = (int) $qid;
      }
    }
  }

  if (empty($selected)) {
    backdrop_set_message(t('No items selected.'), 'warning');
    $form_state['redirect'] = 'admin/config/ai/ai-agents/maintenance/queue';
    return;
  }

  if ($op === 'approve' || $op === 'approve_apply') {
    $approved = ai_agents_maintenance_update_queue_status($selected, 'approved', $GLOBALS['user']->uid);
    backdrop_set_message(t('Approved @count item(s).', ['@count' => $approved]));
  }
  if ($op === 'approve_apply' || $op === 'apply') {
    $applied = ai_agents_maintenance_apply_approved_items(count($selected), $selected);
    backdrop_set_message(t('Applied @count approved item(s).', ['@count' => $applied]));
  }
  if ($op === 'reject') {
    $rejected = ai_agents_maintenance_update_queue_status($selected, 'rejected');
    backdrop_set_message(t('Rejected @count item(s).', ['@count' => $rejected]));
  }

  $form_state['redirect'] = 'admin/config/ai/ai-agents/maintenance/queue';
}

/**
 * Read-only log form.
 */
function ai_agents_maintenance_log_form($form, &$form_state) {
  $items = ai_agents_maintenance_get_queue_items(50);
  $rows = [];

  foreach ($items as $item) {
    $rows[] = [
      check_plain($item['status']),
      check_plain($item['task_type']),
      _ai_agents_maintenance_item_target_label($item),
      check_plain($item['before_value']),
      check_plain($item['after_value']),
      check_plain($item['error_message']),
      format_date($item['updated'], 'short'),
    ];
  }

  $form['log'] = [
    '#theme' => 'table',
    '#header' => [t('Status'), t('Task'), t('Target'), t('Before'), t('After'), t('Error'), t('Updated')],
    '#rows' => $rows,
    '#empty' => t('No maintenance log entries yet.'),
  ];

  return $form;
}

/**
 * Format queue target label.
 */
function _ai_agents_maintenance_item_target_label(array $item) {
  $entity_type = !empty($item['entity_type']) ? $item['entity_type'] : '';
  $entity_id = !empty($item['entity_id']) ? (int) $item['entity_id'] : 0;

  if ($entity_type === 'file' && $entity_id) {
    $file = file_load($entity_id);
    if ($file) {
      return l(check_plain($file->filename), 'file/' . $file->fid . '/manage');
    }
  }
  elseif ($entity_type === 'node' && $entity_id) {
    $node = node_load($entity_id);
    if ($node) {
      return l(check_plain($node->title), 'node/' . $node->nid);
    }
  }
  elseif ($entity_type === 'taxonomy_term' && $entity_id) {
    $term = taxonomy_term_load($entity_id);
    if ($term) {
      return l(check_plain($term->name), 'taxonomy/term/' . $term->tid);
    }
  }
  elseif ($entity_type === 'user' && $entity_id) {
    $u = user_load($entity_id);
    if ($u) {
      return l(check_plain($u->name), 'user/' . $u->uid);
    }
  }
  elseif ($entity_type === 'site' || empty($entity_type)) {
    return '<em>' . t('Site / Global') . '</em>';
  }

  return check_plain(($entity_type ?: 'unknown') . ':' . $entity_id);
}

/**
 * Format queue status label.
 */
function _ai_agents_maintenance_queue_status_label($status) {
  $status = (string) $status;
  $colors = [
    'pending' => '#d97706',   // amber
    'approved' => '#2563eb',  // blue
    'applied' => '#059669',   // green
    'rejected' => '#6b7280',  // gray
    'failed' => '#dc2626',    // red
  ];
  $color = isset($colors[$status]) ? $colors[$status] : '#4b5563';
  return '<span style="display:inline-block;padding:2px 8px;border-radius:3px;background:' . $color . ';color:#fff;font-weight:600;font-size:0.85em;text-transform:uppercase;letter-spacing:0.04em">'
    . check_plain(ucfirst($status)) . '</span>';
}

/**
 * Settings form.
 */
function ai_agents_maintenance_settings_form($form, &$form_state) {
  $config = config('ai_agents_maintenance.settings');

  $form['cron'] = [
    '#type' => 'fieldset',
    '#title' => t('Cron behavior'),
  ];
  $form['cron']['cron_enabled'] = [
    '#type' => 'checkbox',
    '#title' => t('Enable automatic cron scanning'),
    '#description' => t('When disabled, use Run scheduled jobs now on the dashboard to run enabled jobs manually.'),
    '#default_value' => $config->get('cron_enabled') !== NULL ? $config->get('cron_enabled') : 1,
  ];
  $form['cron']['cron_interval'] = [
    '#type' => 'select',
    '#title' => t('Minimum cron interval'),
    '#options' => [
      3600   => t('Hourly'),
      21600  => t('Every 6 hours'),
      86400  => t('Daily'),
      604800 => t('Weekly'),
    ],
    '#default_value' => $config->get('cron_interval') ?: 86400,
  ];
  $form['cron']['apply_batch_size'] = [
    '#type' => 'select',
    '#title' => t('Approved items to apply per cron run'),
    '#options' => [1 => 1, 5 => 5, 10 => 10, 25 => 25],
    '#default_value' => $config->get('apply_batch_size') ?: 5,
  ];

  $cron_uid = (int) $config->get('cron_uid');
  if (empty($cron_uid) || $cron_uid === 1) {
    $form['cron']['security_advisory'] = [
      '#type' => 'help',
      '#markup' => '<div class="messages warning" style="margin: 0.5em 0 1em 0;">'
        . '<strong>' . t('Security advisory: Principle of Least Privilege') . '</strong><br />'
        . t('Select a dedicated active service account with only the permissions its tools require. Scheduled jobs skip execution when the account is missing, inactive, or User 1.')
        . '</div>',
    ];
  }

  $user_options = [
    0 => t('— Select a service account —'),
  ];
  $accounts = db_query('SELECT uid, name FROM {users} WHERE status = 1 AND uid > 1 ORDER BY uid ASC LIMIT 50')->fetchAllKeyed(0, 1);
  foreach ($accounts as $uid => $name) {
    $u = user_load($uid);
    $has_maint = user_access('administer ai maintenance', $u);
    $label = t('UID @uid: @name (@perm)', [
      '@uid' => $uid,
      '@name' => $name,
      '@perm' => $has_maint ? t('Maintenance Admin') : t('Standard User'),
    ]);
    $user_options[$uid] = $label;
  }

  $form['cron']['cron_uid_select'] = [
    '#type' => 'select',
    '#title' => t('Cron service account'),
    '#options' => $user_options,
    '#default_value' => isset($user_options[$cron_uid]) ? $cron_uid : 0,
    '#description' => t('Select an active account with the permissions required by the scheduled tools, or specify a custom UID below.'),
  ];
  $form['cron']['cron_uid'] = [
    '#type' => 'textfield',
    '#title' => t('Custom service account UID'),
    '#description' => t('Specify a custom UID to impersonate. Overrides dropdown selection if entered.'),
    '#default_value' => $cron_uid > 1 && !isset($user_options[$cron_uid]) ? $cron_uid : '',
    '#size' => 10,
    '#element_validate' => ['element_validate_integer_positive'],
  ];

  $tasks = ai_agents_maintenance_get_task_info();
  $task_rows = [];
  foreach ($tasks as $id => $info) {
    $task_rows[] = [
      '<code>' . check_plain($id) . '</code>',
      check_plain($info['label']),
      !empty($info['entity_type']) ? check_plain($info['entity_type']) : '<em>' . t('Global / Site') . '</em>',
      !empty($info['has_automatic_apply']) ? t('Yes (Automated)') : t('No (Advisory)'),
      check_plain($info['description']),
    ];
  }

  $form['registered_tasks'] = [
    '#type' => 'fieldset',
    '#title' => t('Registered maintenance task handlers (@count)', ['@count' => count($tasks)]),
    '#description' => t('Modules register task handlers via <code>hook_ai_agents_maintenance_task_info()</code>. These determine how proposals are validated and applied.'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
  ];
  $form['registered_tasks']['table'] = [
    '#theme' => 'table',
    '#header' => [t('Task Type'), t('Label'), t('Entity Target'), t('Auto-Apply'), t('Description')],
    '#rows' => $task_rows,
  ];

  $form['assistants'] = [
    '#type' => 'fieldset',
    '#title' => t('Scheduled jobs'),
    '#description' => t('Choose an agent or assistant to run and give it a trigger prompt. Use a dedicated audit agent with the audit_list_findings, audit_get_node_content, and audit_propose_edit tools to stage proposed edits in the AI Content Audit action queue. Use maintenance_propose_change for general maintenance proposals.'),
    '#tree' => TRUE,
  ];

  $target_options = ['' => t('— Select agent or assistant —')];
  if (module_exists('ai_assistants')) {
    foreach (ai_assistants_options() as $id => $label) {
      $target_options['assistant:' . $id] = t('Assistant · @label', ['@label' => $label]);
    }
  }
  foreach (ai_agents_list_agent_options() as $id => $label) {
    $target_options['agent:' . $id] = t('Agent · @label', ['@label' => $label]);
  }

  $scheduled = $config->get('scheduled_assistants') ?: [];
  $count = !empty($form_state['assistant_count']) ? $form_state['assistant_count'] : max(3, count($scheduled) + 1);
  for ($i = 0; $i < $count; $i++) {
    $entry = $scheduled[$i] ?? [];
    $target = '';
    if (!empty($entry['assistant_id'])) {
      $target = 'assistant:' . $entry['assistant_id'];
    }
    elseif (!empty($entry['agent_id'])) {
      $target = 'agent:' . $entry['agent_id'];
    }
    $row_options = $target_options;
    if ($target !== '' && !isset($row_options[$target])) {
      $row_options[$target] = t('Unavailable · @target', ['@target' => $target]);
    }

    $form['assistants'][$i] = [
      '#type' => 'fieldset',
      '#title' => t('Job @n', ['@n' => $i + 1]),
      '#collapsible' => TRUE,
      '#collapsed' => $target === '',
    ];
    $form['assistants'][$i]['enabled'] = [
      '#type' => 'checkbox',
      '#title' => t('Enabled'),
      '#default_value' => $entry['enabled'] ?? 0,
    ];
    $form['assistants'][$i]['target'] = [
      '#type' => 'select',
      '#title' => t('Agent or assistant'),
      '#options' => $row_options,
      '#default_value' => $target,
    ];
    $form['assistants'][$i]['prompt'] = [
      '#type' => 'textarea',
      '#title' => t('Trigger prompt'),
      '#description' => t('Sent on each scheduled run. Describe what to inspect, when to propose a change, and how many items to review.'),
      '#default_value' => $entry['prompt'] ?? '',
      '#rows' => 3,
    ];
  }

  $form['add_another'] = [
    '#type' => 'submit',
    '#value' => t('Add another job'),
    '#submit' => ['ai_agents_maintenance_settings_add_another'],
    '#limit_validation_errors' => [],
  ];

  $form['actions'] = ['#type' => 'actions'];
  $form['actions']['submit'] = [
    '#type' => 'submit',
    '#value' => t('Save configuration'),
  ];

  return $form;
}

/**
 * Add another scheduled job row.
 */
function ai_agents_maintenance_settings_add_another($form, &$form_state) {
  $current = !empty($form_state['assistant_count']) ? $form_state['assistant_count'] : max(3, count($form_state['values']['assistants'] ?? []) + 1);
  $form_state['assistant_count'] = $current + 1;
  $form_state['rebuild'] = TRUE;
}

/**
 * Settings form validation.
 */
function ai_agents_maintenance_settings_form_validate($form, &$form_state) {
  $values = $form_state['values'];
  $uid = (int) (!empty($values['cron_uid']) ? $values['cron_uid'] : ($values['cron_uid_select'] ?? 0));
  $has_enabled_job = FALSE;
  foreach (($values['assistants'] ?? []) as $entry) {
    if (!empty($entry['enabled']) && !empty($entry['target'])) {
      $has_enabled_job = TRUE;
      break;
    }
  }
  if (($uid || $has_enabled_job) && !ai_agents_maintenance_service_account($uid)) {
    form_set_error(!empty($values['cron_uid']) ? 'cron_uid' : 'cron_uid_select', t('Select a dedicated active service account other than User 1.'));
  }
  $form_state['maintenance_cron_uid'] = $uid;
}

/**
 * Settings form submit.
 */
function ai_agents_maintenance_settings_form_submit($form, &$form_state) {
  $config = config('ai_agents_maintenance.settings');
  $config->set('cron_enabled', !empty($form_state['values']['cron_enabled']) ? 1 : 0);
  $config->set('cron_interval', (int) $form_state['values']['cron_interval']);
  $config->set('apply_batch_size', (int) $form_state['values']['apply_batch_size']);

  $config->set('cron_uid', $form_state['maintenance_cron_uid'] ?? 0);

  $scheduled = [];
  foreach (($form_state['values']['assistants'] ?? []) as $entry) {
    $target = explode(':', $entry['target'] ?? '', 2);
    if (count($target) !== 2 || $target[1] === '' || !in_array($target[0], ['agent', 'assistant'], TRUE)) {
      continue;
    }
    $scheduled[] = [
      $target[0] . '_id' => $target[1],
      'enabled' => !empty($entry['enabled']) ? 1 : 0,
      'prompt' => trim($entry['prompt'] ?? ''),
    ];
  }
  $config->set('scheduled_assistants', $scheduled);
  $config->save();

  backdrop_set_message(t('Maintenance settings saved.'));
}
