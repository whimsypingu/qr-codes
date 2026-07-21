import numpy as np


def simulate_distribution():
    for ec in np.arange(0.3, 0.71, 0.2):
        demolishable = ec / 2
        data = 1 - ec

        print(f"===================================================")
        print(f"|  EC    |  Data  |  Msg  |  Data-Fix  |  EC-Fix  |")
        print(f"===================================================")
        
        #msg_sub = how much of the remaining data percentage the actual content takes up
        for msg_sub in np.arange(0.1, 1.01, 0.1):
            msg = msg_sub * data
            dummy = data - msg

            #lets say the dummy data is adjusted, further messing with the ec bytes
            data_fix = dummy + demolishable

            #lets say we fix as many ec bytes as possible. number is calculated as relative percentage to the dummy bytes
            penalty = 0.1 #rough estimate of how many ec bytes would not be editable for realistic bounds
            adjustable = max((1 - penalty - msg_sub), 0) * ec
            ec_fix = adjustable + demolishable

            print(f"|  {(ec):.2f}  |  {(data):.2f}  |  {(msg):.2f} |  {(data_fix):.2f}      |  {(ec_fix):.2f}    |")



simulate_distribution()