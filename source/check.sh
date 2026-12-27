set -euo pipefail

cd RTV-UI/source
g++ -O2 -Icore-src/menu -std=c++17 router_test.cpp -o router_test
./router_test
g++ -O2 -Icore-src/menu -std=c++17 fault_test.cpp -o fault_test
./fault_test
g++ -O2 -Icore-src/menu -std=c++17 ballot_test.cpp -o ballot_test
./ballot_test
g++ -O2 -Icore-src/menu -std=c++17 -Iui browser_test.cpp -o browser_check
./browser_check
g++ -O2 -Icore-src/menu -std=c++17 -Iui personal_huds_test.cpp -o owner_check
./owner_check
exit 0