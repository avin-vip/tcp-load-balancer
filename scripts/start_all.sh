#!/bin/bash

echo "======================================"
echo "TCP Load Balancer - Starting Services"
echo "======================================"

if [ ! -f "./backend_server" ] || [ ! -f "./load_balancer" ]; then
    echo "Error: Binaries not found. Run 'make' first."
    exit 1
fi

pkill -f "backend_server" 2>/dev/null || true
pkill -f "load_balancer" 2>/dev/null || true
sleep 1

echo ""
echo "Starting backend servers..."
./backend_server 8001 > backend_8001.log 2>&1 &
echo "  Backend 1 started on port 8001 (PID: $!)"

./backend_server 8002 > backend_8002.log 2>&1 &
echo "  Backend 2 started on port 8002 (PID: $!)"

./backend_server 8003 > backend_8003.log 2>&1 &
echo "  Backend 3 started on port 8003 (PID: $!)"

echo ""
echo "Waiting for backends to initialize..."
sleep 2

echo ""
echo "Starting load balancer..."
./load_balancer > load_balancer.log 2>&1 &
echo "  Load balancer started on port 8000 (PID: $!)"

sleep 1

echo ""
echo "======================================"
echo "Services Ready!"
echo "======================================"
echo ""
echo "Test with: curl http://localhost:8000"
echo "View logs: tail -f load_balancer.log"
echo "Stop all:  ./stop_all.sh"
echo ""
