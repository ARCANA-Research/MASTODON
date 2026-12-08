Every kernel here executes 2^20 (1M) element-wise ADD (e.g., A[i] + B[i])
* We vary the array size from: 32x32--4096x4096
* As we _increase_ the array size, we _decrease_ the number of lanes. Larger arrays = more bulk-parallel work
* We fix it to be 1 front-end controller, with an issue width of 8
