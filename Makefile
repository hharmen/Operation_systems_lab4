all: parent child

parent: parent.c shared.h
	gcc -Wall -Wextra -o parent parent.c

child: child.c shared.h
	gcc -Wall -Wextra -o child child.c

clean:
	rm -f parent child
