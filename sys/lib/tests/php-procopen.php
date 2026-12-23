<?php
/*
 * php-procopen.php -- proc_open(), as often as the Phoronix suite calls it.
 *
 * Two php processes of its `system-info' died in libap's posix_spawn
 * (docs/releases/0.6.md): one in the child, one in ..._actions_destroy().
 *
 *	php php-procopen.php [rounds]
 */
$n = isset($argv[1]) ? (int)$argv[1] : 100;
$bad = 0;
$heap = [];
for ($i = 0; $i < $n; $i++) {
	/* churn the heap, as a real program does */
	for ($j = 0; $j < 200; $j++)
		$heap[($i * 7 + $j) % 997] = str_repeat(chr(65 + $j % 26), ($i * 31 + $j * 17) % 3000);
	$io = [];
	switch ($i % 4) {
	case 0:
		$p = proc_open("echo hello $i", [1 => ['pipe', 'w'], 2 => ['pipe', 'w']], $io);
		break;
	case 1:
		$p = proc_open("cat; echo hello $i", [['pipe', 'r'], ['pipe', 'w'], ['pipe', 'w']], $io, "/tmp");
		fclose($io[0]);
		break;
	case 2:
		$p = proc_open("echo hello $i", [1 => ['pipe', 'w'], 2 => ['file', '/dev/null', 'w']], $io, "/", ['A' => 'b', 'PATH' => getenv('PATH')]);
		break;
	case 3:
		$p = proc_open(['echo', 'hello', (string)$i], [1 => ['pipe', 'w'], 2 => ['redirect', 1]], $io);
		break;
	}
	$s = is_resource($p) ? stream_get_contents($io[1]) : 'no process';
	foreach ($io as $f)
		if (is_resource($f))
			fclose($f);
	$r = is_resource($p) ? proc_close($p) : -1;
	if ($s !== "hello $i\n" || $r !== 0) {
		$bad++;
		echo "FAIL  round $i: status $r, ", json_encode($s), "\n";
	}
	if ($i % 10 == 0 && ($x = shell_exec("echo x$i")) !== "x$i\n") {
		$bad++;
		echo "FAIL  shell_exec, round $i: ", json_encode($x), "\n";
	}
}
echo "$n rounds, $bad failure(s)\n";
exit($bad ? 1 : 0);
