docker network create -d macvlan --subnet=$1/24 --gateway=$2 -o parent=$3 $4

