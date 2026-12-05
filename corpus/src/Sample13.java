public class Sample13 {
    private final int value = 13;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample13().add(1));
    }
}
