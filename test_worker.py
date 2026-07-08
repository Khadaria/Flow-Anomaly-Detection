import sys
import os
from PySide6.QtCore import QCoreApplication

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from gui.execution_panel import ExecutionWorker

def test_worker():
    app = QCoreApplication(sys.argv)
    
    datasets = [{"id": 1, "name": "Flow Dataset"}]
    algorithms = [{"id": 1, "name": "Euclidean"}]
    hyperparameters = {1: {"Threshold": 3.0}}
    
    executable_path = os.path.abspath("main.exe")
    
    worker = ExecutionWorker(executable_path, datasets, algorithms, hyperparameters)
    
    def on_result(res):
        print("Got result:", res)
        app.quit()
        
    def on_error(err):
        print("Error:", err)
        app.quit()
        
    def on_log(msg):
        print("Log:", msg)
        
    worker.result.connect(on_result)
    worker.error.connect(on_error)
    worker.log.connect(on_log)
    
    print("Starting worker...")
    worker.start()
    
    sys.exit(app.exec())

if __name__ == "__main__":
    test_worker()
