<?php

/**
 * Simulates an agent reading an audit report and staging one proposed edit.
 */
class AIMaintenanceTestAdapter extends AITestSupportAdapter {

  public function chatWithTools(string $model, array $messages, array $tools, $temperature, $max_tokens = 1024, string $tool_choice = 'auto', array $context_extra = []): array {
    $results = [];
    foreach ($messages as $message) {
      if ($message['role'] === 'tool') {
        $results[] = json_decode($message['content'], TRUE);
      }
    }

    $response = ['finish_reason' => 'tool_calls', 'content' => '', 'tool_calls' => [], 'raw' => []];
    switch (count($results)) {
      case 0:
        $name = 'audit_list_findings';
        $arguments = ['limit' => 1];
        break;

      case 1:
        $name = 'audit_get_node_content';
        $arguments = ['nid' => $results[0]['findings'][0]['nid']];
        break;

      case 2:
        $name = 'audit_propose_edit';
        $arguments = [
          'nid' => $results[1]['nid'],
          'expected_vid' => $results[1]['vid'],
          'proposed_body' => 'Updated fixture details.',
          'reason' => 'Refresh the example.',
        ];
        break;

      default:
        $response['finish_reason'] = 'stop';
        $response['content'] = 'Review the proposed draft in the audit queue.';
        return $response;
    }

    $response['tool_calls'][] = [
      'id' => 'audit-' . count($results),
      'name' => $name,
      'arguments' => $arguments,
    ];
    return $response;
  }

}
