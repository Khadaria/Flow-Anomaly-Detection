$algos = 1..15
$datasets = 1..2

foreach ($algo in $algos) {
    foreach ($ds in $datasets) {
        $dsName = if ($ds -eq 1) { "Flow" } else { "TimeSeries" }
        $algoName = switch ($algo) {
            1 { "Euclidean" }
            2 { "Manhattan" }
            3 { "Mahalanobis" }
            4 { "Holt-Winters" }
            5 { "Isolation Forest" }
            6 { "COPOD" }
            7 { "RRCF" }
            8 { "Page-Hinkley" }
            9 { "Bloom Filter" }
            10 { "ADWIN" }
            11 { "CUSUM" }
            12 { "K-Means" }
            13 { "Reservoir Sampling" }
            14 { "Count-Min Sketch" }
            15 { "EWMA" }
        }
        
        Write-Host "Running $algoName on $dsName..."
        
        # We need to send 3 or 4 enters depending on the algorithm. 
        # Actually, let's just send the algo, ds, and a bunch of empty lines for defaults.
        $inputString = "$algo`n$ds`n`n`n`n`n`n"
        
        $output = $inputString | .\main.exe
        
        # Parse the output to find F1 Score and TP, FP, TN, FN
        $f1 = "N/A"
        $tp = "N/A"
        $fp = "N/A"
        $tn = "N/A"
        $fn = "N/A"
        
        foreach ($line in $output) {
            if ($line -match "^F1 Score\s+([\d\.]+)") { $f1 = $matches[1] }
            if ($line -match "^True Positives\s+(\d+)") { $tp = $matches[1] }
            if ($line -match "^False Positives\s+(\d+)") { $fp = $matches[1] }
            if ($line -match "^True Negatives\s+(\d+)") { $tn = $matches[1] }
            if ($line -match "^False Negatives\s+(\d+)") { $fn = $matches[1] }
        }
        
        Write-Host "  -> TP:$tp FP:$fp TN:$tn FN:$fn F1:$f1"
    }
}
