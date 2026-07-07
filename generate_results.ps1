$header = "Dataset,Algorithm,Threshold,TP,FP,TN,FN,Accuracy,Precision,Recall,F1_Score,Latency_ms,CPU_us,Peak_RAM_KB,Disk_IO_Bytes"
Set-Content -Path results.csv -Value $header -Encoding ASCII

$algos = 1..15
$datasets = 1..2

foreach ($algo in $algos) {
    foreach ($ds in $datasets) {
        $output = .\main.exe $algo $ds
        foreach ($line in $output) {
            if ($line -match "(Flow|TimeSeries),") {
                $cleanLine = $line -replace "^> ", ""
                Add-Content -Path results.csv -Value $cleanLine -Encoding ASCII
            }
        }
    }
}
Write-Host "Results generation complete!"
