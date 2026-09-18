PROGRAMS = factorial prime armstrong triangular butterfly_effect 

all: $(PROGRAMS)

%: %.mc driver.c
	gcc -x c $< driver.c -o $@

clean:
	rm -f $(PROGRAMS)
